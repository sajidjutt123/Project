#define _CRT_SECURE_NO_WARNINGS   // for ctime on Visual Studio

#include <iostream>
#include <fstream>
#include <string>
#include <ctime>
#include <cstdlib>
#include <cctype>
#include <limits>

using namespace std;

const int MAX_QUESTIONS = 200;   // max questions per file
const int MAX_QUIZ_QUESTIONS = 10;    // questions per quiz
const int MAX_WRONG_QUESTIONS = 50;    // for review/logging
const int MAX_HIGHSCORES = 100;

// -------------------- Data Structures --------------------

struct Question {
    string category;
    string text;
    string options[4];
    int    correctOption;   // 1-4
    char   difficulty;      // 'E', 'M', 'H'
};

struct Lifelines {
    bool used5050;
    bool usedSkip;
    bool usedReplace;
    bool usedExtraTime;
};

struct HighScore {
    string name;
    int    score;
};

// -------------------- Function Prototypes --------------------

void mainMenu();
void startQuiz();
void viewHighScores();
bool exitGame();   // returns true if user really wants to exit

void loadQuestionsFromFile(string fileName, string categoryName,
    char difficultyFilter,
    Question questions[], int& count);

int  getRandomNumber(int min, int max);
int  getRandomUnusedQuestionIndex(int total, bool asked[]);

int  difficultyPenalty(char diff);
void pressEnterToContinue();

int  askQuestion(const Question& q, int questionNumber,
    Lifelines& life,
    int& score, int& correctCount, int& wrongCount,
    int& streak,
    Question wrongQuestions[], int& wrongQuestionCount);

void saveHighScore(const string& playerName, int score);
void showTopHighScores();

void logQuizSession(const string& playerName, int score,
    int correctCount, int wrongCount,
    Question wrongQuestions[], int wrongQCount);

void reviewWrongQuestions(Question wrongQuestions[], int wrongCount);

// -------------------- Utility Functions --------------------

int getRandomNumber(int min, int max) {
    return min + rand() % (max - min + 1);
}

int difficultyPenalty(char diff) {
    diff = toupper(diff);
    if (diff == 'E') return 2;   // -2 for easy
    if (diff == 'M') return 3;   // -3 for medium
    return 5;                    // -5 for hard
}

void pressEnterToContinue() {
    cout << "\nPress Enter to continue...";
    cin.ignore(numeric_limits<streamsize>::max(), '\n');
    cin.get();
}

// choose a random question index that has not been used yet
int getRandomUnusedQuestionIndex(int total, bool asked[]) {
    int notAsked = 0;
    for (int i = 0; i < total; i++) {
        if (!asked[i]) notAsked++;
    }
    if (notAsked == 0) return -1;

    int target = getRandomNumber(1, notAsked);
    int count = 0;
    for (int i = 0; i < total; i++) {
        if (!asked[i]) {
            count++;
            if (count == target) return i;
        }
    }
    return -1;
}

// -------------------- File: Load Questions --------------------

void loadQuestionsFromFile(string fileName, string categoryName,
    char difficultyFilter,
    Question questions[], int& count) {
    ifstream fin(fileName.c_str());
    count = 0;

    if (!fin) {
        cout << "Error: Could not open file " << fileName << endl;
        return;
    }

    string line;
    while (getline(fin, line)) {
        if (line.size() == 0) continue;   // skip blank lines
        char diff = line[0];              // difficulty char

        string questionText;
        if (!getline(fin, questionText)) break;

        string opts[4];
        for (int i = 0; i < 4; i++) {
            if (!getline(fin, opts[i])) {
                fin.close();
                return;
            }
        }

        string ansLine;
        if (!getline(fin, ansLine)) break;

        if (toupper(diff) == toupper(difficultyFilter)) {
            if (count >= MAX_QUESTIONS) break;

            questions[count].category = categoryName;
            questions[count].difficulty = diff;
            questions[count].text = questionText;
            questions[count].correctOption = atoi(ansLine.c_str());
            if (questions[count].correctOption < 1 ||
                questions[count].correctOption > 4) {
                questions[count].correctOption = 1;
            }
            for (int i = 0; i < 4; i++) {
                questions[count].options[i] = opts[i];
            }
            count++;
        }
    }
    fin.close();
}

// -------------------- Ask One Question --------------------

int askQuestion(const Question& originalQ, int questionNumber,
    Lifelines& life,
    int& score, int& correctCount, int& wrongCount,
    int& streak,
    Question wrongQuestions[], int& wrongQuestionCount) {

    Question q = originalQ;    // local copy for review

    // indices to shuffle options
    int optionIndex[4] = { 0, 1, 2, 3 };
    for (int i = 0; i < 4; i++) {
        int j = getRandomNumber(0, 3);
        int temp = optionIndex[i];
        optionIndex[i] = optionIndex[j];
        optionIndex[j] = temp;
    }
    int activeOptions = 4;

    bool extraTimeThisQuestion = false;

    // ---------- Show question and lifelines ----------
    cout << "\n============================================\n";
    cout << "                  Quiz Time!                \n";
    cout << "============================================\n\n";

    cout << "Question " << questionNumber << ": " << q.text << "\n\n";

    for (int i = 0; i < activeOptions; i++) {
        int idx = optionIndex[i];
        cout << (i + 1) << ". " << q.options[idx] << "\n";
    }
    cout << "\n";

    cout << "Available Lifelines:\n";
    cout << "1. 50/50           : "
        << (life.used5050 ? "USED" : "Available") << "\n";
    cout << "2. Skip Question   : "
        << (life.usedSkip ? "USED" : "Available") << "\n";
    cout << "3. Replace Question: "
        << (life.usedReplace ? "USED" : "Available") << "\n";
    cout << "4. Extra Time      : "
        << (life.usedExtraTime ? "USED" : "Available") << "\n\n";

    char useLife;
    cout << "Do you want to use a lifeline? (Y/N): ";
    cin >> useLife;

    if (useLife == 'Y' || useLife == 'y') {
        int lifeChoice;
        cout << "Enter lifeline number (1-4): ";
        cin >> lifeChoice;

        switch (lifeChoice) {
        case 1: // 50/50
            if (!life.used5050) {
                life.used5050 = true;

                int correctOriginalIndex = q.correctOption - 1;
                int correctPos = -1;
                for (int i = 0; i < activeOptions; i++) {
                    if (optionIndex[i] == correctOriginalIndex) {
                        correctPos = i;
                        break;
                    }
                }

                int wrongPos[3];
                int wrongCountLocal = 0;
                for (int i = 0; i < activeOptions; i++) {
                    if (i != correctPos) {
                        wrongPos[wrongCountLocal++] = i;
                    }
                }

                int keepWrongPos = wrongPos[getRandomNumber(0,
                    wrongCountLocal - 1)];

                int newIndices[2];
                newIndices[0] = optionIndex[correctPos];
                newIndices[1] = optionIndex[keepWrongPos];

                if (getRandomNumber(0, 1) == 1) {
                    int temp = newIndices[0];
                    newIndices[0] = newIndices[1];
                    newIndices[1] = temp;
                }

                optionIndex[0] = newIndices[0];
                optionIndex[1] = newIndices[1];
                activeOptions = 2;

                cout << "\n50/50 lifeline applied. Two options remain.\n";
            }
            else {
                cout << "\n50/50 lifeline already used.\n";
            }
            break;

        case 2: // Skip
            if (!life.usedSkip) {
                life.usedSkip = true;
                streak = 0;
                cout << "\nYou used Skip Question. Moving to next question...\n";
                pressEnterToContinue();
                return 1;  // skipped
            }
            else {
                cout << "\nSkip Question lifeline already used.\n";
            }
            break;

        case 3: // Replace
            if (!life.usedReplace) {
                life.usedReplace = true;
                streak = 0;
                cout << "\nYou used Replace Question. A new question will appear.\n";
                pressEnterToContinue();
                return 2;  // replace
            }
            else {
                cout << "\nReplace Question lifeline already used.\n";
            }
            break;

        case 4: // Extra Time
            if (!life.usedExtraTime) {
                life.usedExtraTime = true;
                extraTimeThisQuestion = true;
                cout << "\nExtra Time lifeline activated! +10 seconds.\n";
            }
            else {
                cout << "\nExtra Time lifeline already used.\n";
            }
            break;

        default:
            cout << "\nInvalid lifeline choice.\n";
        }
    }

    // ---------- Timed answer ----------
    cout << "\n============================================\n";
    cout << "               Answer Quickly!              \n";
    cout << "============================================\n\n";

    cout << "Question " << questionNumber << ": " << q.text << "\n\n";
    for (int i = 0; i < activeOptions; i++) {
        int idx = optionIndex[i];
        cout << (i + 1) << ". " << q.options[idx] << "\n";
    }
    cout << "\n";

    int timeLimit = 10;
    if (extraTimeThisQuestion) timeLimit += 10;

    cout << "Time Remaining: " << timeLimit << " seconds...\n";

    time_t startTime = time(NULL);
    int answer;
    cout << "Enter your answer (1-" << activeOptions << "): ";
    cin >> answer;
    time_t endTime = time(NULL);
    int timeTaken = (int)(endTime - startTime);

    // Time up
    if (timeTaken > timeLimit) {
        cout << "\n============================================\n";
        cout << "                 Time's Up!                 \n";
        cout << "============================================\n\n";
        int penalty = difficultyPenalty(q.difficulty);
        score -= penalty;
        wrongCount++;
        streak = 0;
        cout << "You did not answer in time.\n";
        cout << "Penalty: -" << penalty << " points.\n";
        if (wrongQuestionCount < MAX_WRONG_QUESTIONS) {
            wrongQuestions[wrongQuestionCount++] = q;
        }
        pressEnterToContinue();
        return 0;
    }

    if (answer < 1 || answer > activeOptions) {
        cout << "\nInvalid choice. This is counted as wrong.\n";
        int penalty = difficultyPenalty(q.difficulty);
        score -= penalty;
        wrongCount++;
        streak = 0;
        cout << "Penalty: -" << penalty << " points.\n";
        if (wrongQuestionCount < MAX_WRONG_QUESTIONS) {
            wrongQuestions[wrongQuestionCount++] = q;
        }
        pressEnterToContinue();
        return 0;
    }

    int chosenOriginalIndex = optionIndex[answer - 1];

    // ---------- Check Correct / Wrong ----------
    if (chosenOriginalIndex == q.correctOption - 1) {
        cout << "\n============================================\n";
        cout << "                  Correct!                  \n";
        cout << "============================================\n\n";
        cout << "Great job! You've earned 10 points.\n";
        score += 10;
        correctCount++;
        streak++;

        // Streak bonuses
        if (streak == 3) {
            score += 5;
            cout << "Streak Bonus! +5 points for 3 correct answers in a row.\n";
        }
        else if (streak == 5) {
            score += 15;
            cout << "Streak Bonus! +15 points for 5 correct answers in a row.\n";
        }
        pressEnterToContinue();
    }
    else {
        cout << "\n============================================\n";
        cout << "                   Wrong!                   \n";
        cout << "============================================\n\n";
        int penalty = difficultyPenalty(q.difficulty);
        score -= penalty;
        wrongCount++;
        streak = 0;
        cout << "The correct answer is: "
            << q.options[q.correctOption - 1] << ".\n";
        cout << "Penalty: -" << penalty << " points.\n";
        if (wrongQuestionCount < MAX_WRONG_QUESTIONS) {
            wrongQuestions[wrongQuestionCount++] = q;
        }
        pressEnterToContinue();
    }

    return 0; // normal answer
}

// -------------------- High Scores --------------------

void saveHighScore(const string& playerName, int score) {
    ofstream fout("high_scores.txt", ios::app);
    if (!fout) return;

    time_t now = time(NULL);
    string dateStr = ctime(&now);  // has newline

    // store: name score date
    fout << playerName << " " << score << " " << dateStr;
    fout.close();
}

void showTopHighScores() {
    HighScore list[MAX_HIGHSCORES];
    int count = 0;

    ifstream fin("high_scores.txt");
    if (!fin) {
        cout << "\nNo high scores yet.\n";
        return;
    }

    while (count < MAX_HIGHSCORES && fin >> list[count].name >> list[count].score) {
        string restOfLine;
        getline(fin, restOfLine); // discard date
        count++;
    }
    fin.close();

    // bubble sort by score (descending)
    for (int i = 0; i < count - 1; i++) {
        for (int j = 0; j < count - 1 - i; j++) {
            if (list[j].score < list[j + 1].score) {
                HighScore temp = list[j];
                list[j] = list[j + 1];
                list[j + 1] = temp;
            }
        }
    }

    cout << "\n============================================\n";
    cout << "                 High Scores                \n";
    cout << "============================================\n\n";

    if (count == 0) {
        cout << "No scores available yet.\n";
    }
    else {
        int toShow = (count < 5) ? count : 5;
        for (int i = 0; i < toShow; i++) {
            cout << (i + 1) << ". " << list[i].name
                << " - " << list[i].score << " points\n";
        }
    }
}

// -------------------- Quiz Logging & Review --------------------

void logQuizSession(const string& playerName, int score,
    int correctCount, int wrongCount,
    Question wrongQuestions[], int wrongQCount) {

    ofstream logFile("quiz_logs.txt", ios::app);
    if (!logFile) return;

    time_t now = time(NULL);
    string dateStr = ctime(&now);

    logFile << "Player: " << playerName << "\n";
    logFile << "Date:   " << dateStr;
    logFile << "Score:  " << score << "\n";
    logFile << "Correct Answers: " << correctCount << "\n";
    logFile << "Wrong Answers:   " << wrongCount << "\n";
    logFile << "Wrong / Unanswered Questions:\n";

    for (int i = 0; i < wrongQCount; i++) {
        logFile << "Q" << (i + 1) << ": " << wrongQuestions[i].text << "\n";
        logFile << "Correct: "
            << wrongQuestions[i].options[wrongQuestions[i].correctOption - 1]
            << "\n";
    }

    logFile << "--------------------------------------------\n\n";
    logFile.close();
}

void reviewWrongQuestions(Question wrongQuestions[], int wrongCount) {
    if (wrongCount == 0) {
        cout << "\nYou did not get any question wrong. Great job!\n";
        return;
    }

    cout << "\n============================================\n";
    cout << "           Review Wrong Questions           \n";
    cout << "============================================\n\n";

    for (int i = 0; i < wrongCount; i++) {
        cout << "Question " << (i + 1) << ": "
            << wrongQuestions[i].text << "\n";
        for (int j = 0; j < 4; j++) {
            cout << " " << (j + 1) << ". "
                << wrongQuestions[i].options[j] << "\n";
        }
        cout << "Correct Answer: "
            << wrongQuestions[i].options[
                wrongQuestions[i].correctOption - 1]
            << "\n\n";
    }
}

// -------------------- Start Quiz --------------------

void startQuiz() {
    string playerName;
    cout << "\nEnter your name: ";
    cin >> playerName;  // simple single-word name for PF

    // Category selection
    cout << "\nSelect Category:\n";
    cout << "1. Science\n";
    cout << "2. Computer\n";
    cout << "3. Sports\n";
    cout << "4. History\n";
    cout << "5. IQ/Logic\n";
    cout << "Enter your choice (1-5): ";

    int catChoice;
    cin >> catChoice;

    string fileName, categoryName;
    switch (catChoice) {
    case 1: fileName = "science.txt";  categoryName = "Science";  break;
    case 2: fileName = "computer.txt"; categoryName = "Computer"; break;
    case 3: fileName = "sports.txt";   categoryName = "Sports";   break;
    case 4: fileName = "history.txt";  categoryName = "History";  break;
    case 5: fileName = "iq.txt";       categoryName = "IQ/Logic"; break;
    default:
        cout << "Invalid category.\n";
        pressEnterToContinue();
        return;
    }

    // Difficulty selection
    cout << "\nSelect Difficulty Level:\n";
    cout << "1. Easy\n";
    cout << "2. Medium\n";
    cout << "3. Hard\n";
    cout << "Enter your choice (1-3): ";

    int diffChoice;
    cin >> diffChoice;
    char diffChar;
    if (diffChoice == 1) diffChar = 'E';
    else if (diffChoice == 2) diffChar = 'M';
    else                      diffChar = 'H';

    Question allQuestions[MAX_QUESTIONS];
    int totalQuestions = 0;

    loadQuestionsFromFile(fileName, categoryName,
        diffChar, allQuestions, totalQuestions);

    if (totalQuestions == 0) {
        cout << "\nNo questions available for this category and difficulty.\n";
        pressEnterToContinue();
        return;
    }

    bool asked[MAX_QUESTIONS];
    for (int i = 0; i < totalQuestions; i++) {
        asked[i] = false;
    }

    Lifelines life;
    life.used5050 = false;
    life.usedSkip = false;
    life.usedReplace = false;
    life.usedExtraTime = false;

    int score = 0;
    int correctCount = 0;
    int wrongCount = 0;
    int streak = 0;

    Question wrongQuestions[MAX_WRONG_QUESTIONS];
    int wrongQuestionCount = 0;

    int questionsAsked = 0;

    for (int qNum = 1; qNum <= MAX_QUIZ_QUESTIONS; qNum++) {
        int index = getRandomUnusedQuestionIndex(totalQuestions, asked);
        if (index == -1) break;   // no more questions

        int result;
        do {
            result = askQuestion(allQuestions[index], qNum, life,
                score, correctCount, wrongCount,
                streak, wrongQuestions, wrongQuestionCount);

            if (result == 2) { // replace
                index = getRandomUnusedQuestionIndex(totalQuestions, asked);
                if (index == -1) break;
            }
        } while (result == 2 && index != -1);

        if (index == -1) break;
        asked[index] = true;
        questionsAsked++;
    }

    // -------------------- Quiz Completed Screen --------------------
    cout << "\n============================================\n";
    cout << "               Quiz Completed!              \n";
    cout << "============================================\n\n";

    cout << "Your Final Score: " << score << " Points\n\n";
    cout << "Correct Answers: " << correctCount << "\n";
    cout << "Wrong Answers:   " << wrongCount << "\n\n";

    cout << "Thank you for playing QuizMaster!\n\n";

    // Review wrong questions
    char review;
    cout << "Do you want to review the questions you got wrong? (Y/N): ";
    cin >> review;
    if (review == 'Y' || review == 'y') {
        reviewWrongQuestions(wrongQuestions, wrongQuestionCount);
    }

    // Save high score and log session
    saveHighScore(playerName, score);
    logQuizSession(playerName, score,
        correctCount, wrongCount,
        wrongQuestions, wrongQuestionCount);

    // Replay option
    char replay;
    cout << "\nDo you want to play again? (Y/N): ";
    cin >> replay;
    if (replay == 'Y' || replay == 'y') {
        startQuiz();
        return;
    }

    pressEnterToContinue();
}

// -------------------- View High Scores --------------------

void viewHighScores() {
    showTopHighScores();
    pressEnterToContinue();
}

// -------------------- Exit Game --------------------

bool exitGame() {
    cout << "\n============================================\n";
    cout << "                 Exit Game                  \n";
    cout << "============================================\n\n";

    char confirm;
    cout << "Are you sure you want to exit? (Y/N): ";
    cin >> confirm;

    if (confirm == 'Y' || confirm == 'y') {
        cout << "\nThank you for playing QuizMaster! Goodbye!\n\n";
        pressEnterToContinue();
        return true;
    }
    else {
        cout << "\nExit cancelled. Returning to main menu...\n";
        pressEnterToContinue();
        return false;
    }
}

// -------------------- Main Menu --------------------

void mainMenu() {
    bool exitRequested = false;

    while (!exitRequested) {
        cout << "============================================\n";
        cout << "            Welcome to QuizMaster!          \n";
        cout << "============================================\n\n";

        cout << "1. Start Quiz\n";
        cout << "2. View High Scores\n";
        cout << "3. Exit Game\n\n";
        cout << "Please select an option (1-3): ";

        int choice;
        cin >> choice;

        switch (choice) {
        case 1:
            startQuiz();
            break;
        case 2:
            viewHighScores();
            break;
        case 3:
            exitRequested = exitGame();
            break;
        default:
            cout << "\nInvalid choice. Please try again.\n";
            pressEnterToContinue();
        }
    }
}

// -------------------- main --------------------

int main() {
    srand((unsigned int)time(NULL));   // seed random generator
    mainMenu();
    return 0;
}