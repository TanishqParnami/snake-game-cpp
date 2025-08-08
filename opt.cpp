#include <iostream>
#include <deque>
#include <unordered_set>
#include <vector>
#include <random>
#include <chrono>
#include <thread>
#include <fstream>
#include <algorithm>
#include <iomanip>

#ifdef _WIN32
    #include <conio.h>
    #include <windows.h>
#else
    #include <termios.h>
    #include <unistd.h>
    #include <fcntl.h>
#endif

using namespace std;
using namespace chrono;

// Game Configuration
namespace GameConfig {
    const int GRID_WIDTH = 25;
    const int GRID_HEIGHT = 20;
    const int MIN_DELAY = 50;
    const int MAX_DELAY = 300;
    const int SPEED_INCREASE_INTERVAL = 5;
    const string SAVE_FILE = "snake_highscore.dat";
}

// Visual Elements
namespace Visual {
    const char EMPTY = '.';
    const char SNAKE_HEAD = '@';
    const char SNAKE_BODY = 'O';
    const char FOOD = '*';
    const char WALL = '#';
    const char SPECIAL_FOOD = '$';
}

// Directions with better encapsulation
enum class Direction { UP, DOWN, LEFT, RIGHT, NONE };

// Position struct for better code organization
struct Position {
    int x, y;
    
    Position(int x = 0, int y = 0) : x(x), y(y) {}
    
    bool operator==(const Position& other) const {
        return x == other.x && y == other.y;
    }
    
    Position operator+(const Position& other) const {
        return Position(x + other.x, y + other.y);
    }
    
    // Hash function for unordered_set
    struct Hash {
        size_t operator()(const Position& pos) const {
            return hash<int>()(pos.x) ^ (hash<int>()(pos.y) << 1);
        }
    };
};

// Game Statistics
struct GameStats {
    int score = 0;
    int level = 1;
    int foodEaten = 0;
    int specialFoodEaten = 0;
    steady_clock::time_point startTime;
    
    GameStats() : startTime(steady_clock::now()) {}
    
    int getPlayTime() const {
        auto now = steady_clock::now();
        return duration_cast<seconds>(now - startTime).count();
    }
    
    int calculateLevel() const {
        return 1 + foodEaten / GameConfig::SPEED_INCREASE_INTERVAL;
    }
};

// Enhanced Snake Game Class
class SnakeGame {
private:
    deque<Position> snake;
    unordered_set<Position, Position::Hash> snakeSet; // O(1) collision detection
    Position food;
    Position specialFood;
    Direction currentDir;
    Direction nextDir; // Buffer for smoother input
    GameStats stats;
    bool gameOver;
    bool paused;
    int gameDelay;
    
    // Random number generation
    mt19937 rng;
    uniform_int_distribution<int> widthDist;
    uniform_int_distribution<int> heightDist;
    
    // Cross-platform utilities
    void clearScreen() {
        #ifdef _WIN32
            system("cls");
        #else
            system("clear");
        #endif
    }
    
    void gotoxy(int x, int y) {
        #ifdef _WIN32
            COORD coord;
            coord.X = x;
            coord.Y = y;
            SetConsoleCursorPosition(GetStdHandle(STD_OUTPUT_HANDLE), coord);
        #else
            cout << "\033[" << y << ";" << x << "H";
        #endif
    }
    
    bool kbhit() {
        #ifdef _WIN32
            return _kbhit();
        #else
            int ch = getchar();
            if (ch != EOF) {
                ungetc(ch, stdin);
                return true;
            }
            return false;
        #endif
    }
    
    char getch() {
        #ifdef _WIN32
            return _getch();
        #else
            return getchar();
        #endif
    }

public:
    SnakeGame() : 
        currentDir(Direction::RIGHT),
        nextDir(Direction::RIGHT),
        gameOver(false),
        paused(false),
        gameDelay(GameConfig::MAX_DELAY),
        rng(chrono::steady_clock::now().time_since_epoch().count()),
        widthDist(1, GameConfig::GRID_WIDTH - 2),
        heightDist(1, GameConfig::GRID_HEIGHT - 2) {
        
        initialize();
    }
    
    void initialize() {
        // Initialize snake in center
        Position center(GameConfig::GRID_WIDTH / 2, GameConfig::GRID_HEIGHT / 2);
        snake.clear();
        snakeSet.clear();
        
        snake.push_back(center);
        snakeSet.insert(center);
        
        // Generate initial food
        generateFood();
        generateSpecialFood();
        
        stats = GameStats();
        gameOver = false;
        paused = false;
    }
    
    void generateFood() {
        do {
            food = Position(widthDist(rng), heightDist(rng));
        } while (snakeSet.count(food) || food == specialFood);
    }
    
    void generateSpecialFood() {
        // Special food appears every 3 regular foods
        if (stats.foodEaten > 0 && stats.foodEaten % 3 == 0) {
            do {
                specialFood = Position(widthDist(rng), heightDist(rng));
            } while (snakeSet.count(specialFood) || specialFood == food);
        } else {
            specialFood = Position(-1, -1); // Invalid position when not active
        }
    }
    
    void drawBorder() {
        // Top border
        for (int x = 0; x < GameConfig::GRID_WIDTH; x++) {
            cout << Visual::WALL;
        }
        cout << endl;
        
        // Side borders and content
        for (int y = 1; y < GameConfig::GRID_HEIGHT - 1; y++) {
            cout << Visual::WALL;
            for (int x = 1; x < GameConfig::GRID_WIDTH - 1; x++) {
                Position pos(x, y);
                if (pos == snake.front()) {
                    cout << Visual::SNAKE_HEAD;
                } else if (snakeSet.count(pos)) {
                    cout << Visual::SNAKE_BODY;
                } else if (pos == food) {
                    cout << Visual::FOOD;
                } else if (pos == specialFood && specialFood.x != -1) {
                    cout << Visual::SPECIAL_FOOD;
                } else {
                    cout << Visual::EMPTY;
                }
            }
            cout << Visual::WALL << endl;
        }
        
        // Bottom border
        for (int x = 0; x < GameConfig::GRID_WIDTH; x++) {
            cout << Visual::WALL;
        }
        cout << endl;
    }
    
    void drawUI() {
        cout << "\n=== SNAKE GAME ===" << endl;
        cout << "Score: " << stats.score 
             << " | Level: " << stats.calculateLevel()
             << " | Food: " << stats.foodEaten 
             << " | Time: " << stats.getPlayTime() << "s" << endl;
        cout << "\nControls: W/A/S/D - Move | P - Pause | Q - Quit" << endl;
        
        if (specialFood.x != -1) {
            cout << "Special food available! Worth 5 points!" << endl;
        }
        
        if (paused) {
            cout << "\n*** GAME PAUSED - Press P to continue ***" << endl;
        }
    }
    
    void render() {
        clearScreen();
        drawBorder();
        drawUI();
    }
    
    Direction getOppositeDirection(Direction dir) {
        switch (dir) {
            case Direction::UP: return Direction::DOWN;
            case Direction::DOWN: return Direction::UP;
            case Direction::LEFT: return Direction::RIGHT;
            case Direction::RIGHT: return Direction::LEFT;
            default: return Direction::NONE;
        }
    }
    
    void handleInput() {
        if (kbhit()) {
            char key = tolower(getch());
            Direction newDir = currentDir;
            
            switch (key) {
                case 'w': newDir = Direction::UP; break;
                case 's': newDir = Direction::DOWN; break;
                case 'a': newDir = Direction::LEFT; break;
                case 'd': newDir = Direction::RIGHT; break;
                case 'p': 
                    paused = !paused;
                    return;
                case 'q': 
                    gameOver = true;
                    return;
                case 'r':
                    if (gameOver) {
                        initialize();
                        return;
                    }
                    break;
            }
            
            // Prevent immediate reverse direction
            if (newDir != getOppositeDirection(currentDir)) {
                nextDir = newDir;
            }
        }
    }
    
    bool isValidPosition(const Position& pos) {
        return pos.x > 0 && pos.x < GameConfig::GRID_WIDTH - 1 &&
               pos.y > 0 && pos.y < GameConfig::GRID_HEIGHT - 1;
    }
    
    Position getDirectionVector(Direction dir) {
        switch (dir) {
            case Direction::UP: return Position(0, -1);
            case Direction::DOWN: return Position(0, 1);
            case Direction::LEFT: return Position(-1, 0);
            case Direction::RIGHT: return Position(1, 0);
            default: return Position(0, 0);
        }
    }
    
    void update() {
        if (paused || gameOver) return;
        
        // Apply buffered direction change
        currentDir = nextDir;
        
        // Calculate new head position
        Position newHead = snake.front() + getDirectionVector(currentDir);
        
        // Check wall collision
        if (!isValidPosition(newHead)) {
            gameOver = true;
            return;
        }
        
        // Check self collision
        if (snakeSet.count(newHead)) {
            gameOver = true;
            return;
        }
        
        // Add new head
        snake.push_front(newHead);
        snakeSet.insert(newHead);
        
        // Check food collision
        bool ateFood = false;
        int points = 0;
        
        if (newHead == food) {
            stats.foodEaten++;
            points = 1;
            ateFood = true;
            generateFood();
            generateSpecialFood();
        } else if (newHead == specialFood && specialFood.x != -1) {
            stats.specialFoodEaten++;
            points = 5;
            ateFood = true;
            specialFood = Position(-1, -1); // Remove special food
        }
        
        if (ateFood) {
            stats.score += points;
            // Increase speed based on level
            int newLevel = stats.calculateLevel();
            if (newLevel != stats.level) {
                stats.level = newLevel;
                gameDelay = max(GameConfig::MIN_DELAY, 
                    GameConfig::MAX_DELAY - (stats.level - 1) * 30);
            }
        } else {
            // Remove tail if no food eaten
            Position tail = snake.back();
            snake.pop_back();
            snakeSet.erase(tail);
        }
    }
    
    void saveHighScore() {
        ofstream file(GameConfig::SAVE_FILE);
        if (file.is_open()) {
            file << stats.score << endl;
            file << stats.foodEaten << endl;
            file << stats.specialFoodEaten << endl;
            file << stats.getPlayTime() << endl;
            file.close();
        }
    }
    
    void loadHighScore() {
        ifstream file(GameConfig::SAVE_FILE);
        if (file.is_open()) {
            int highScore, highFood, highSpecial, highTime;
            file >> highScore >> highFood >> highSpecial >> highTime;
            
            cout << "\n=== HIGH SCORES ===" << endl;
            cout << "Best Score: " << highScore << endl;
            cout << "Most Food: " << highFood << endl;
            cout << "Special Food: " << highSpecial << endl;
            cout << "Longest Time: " << highTime << "s" << endl;
            file.close();
        }
    }
    
    void showGameOver() {
        clearScreen();
        cout << "\n" << string(20, '=') << endl;
        cout << "      GAME OVER!" << endl;
        cout << string(20, '=') << endl;
        
        cout << "\nFinal Statistics:" << endl;
        cout << "Score: " << stats.score << endl;
        cout << "Level Reached: " << stats.level << endl;
        cout << "Food Eaten: " << stats.foodEaten << endl;
        cout << "Special Food: " << stats.specialFoodEaten << endl;
        cout << "Play Time: " << stats.getPlayTime() << " seconds" << endl;
        cout << "Snake Length: " << snake.size() << endl;
        
        saveHighScore();
        loadHighScore();
        
        cout << "\nPress R to restart or Q to quit..." << endl;
    }
    
    void run() {
        cout << "Welcome to Enhanced Snake Game!" << endl;
        cout << "Loading..." << endl;
        this_thread::sleep_for(milliseconds(1000));
        
        while (true) {
            if (!gameOver) {
                render();
                handleInput();
                update();
                this_thread::sleep_for(milliseconds(gameDelay));
            } else {
                showGameOver();
                char key = tolower(getch());
                if (key == 'r') {
                    initialize();
                } else if (key == 'q') {
                    break;
                }
            }
        }
        
        cout << "\nThanks for playing!" << endl;
    }
};

int main() {
    try {
        SnakeGame game;
        game.run();
    } catch (const exception& e) {
        cerr << "Error: " << e.what() << endl;
        return 1;
    }
    
    return 0;
}