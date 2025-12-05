
#include <iostream>
#include <string>
#include <vector>
#include <algorithm>
#include <fstream>
#include <ctime>
#include <cctype>
#include <map>

using namespace std;

// ---------------------------- Utility helpers ----------------------------

string toLower(string s) {
    transform(s.begin(), s.end(), s.begin(), ::tolower);
    return s;
}

bool containsWord(const string &text, const string &word) {
    // check word as substring but ensure word boundary around (simple)
    string t = " " + toLower(text) + " ";
    string w = " " + toLower(word) + " ";
    return t.find(w) != string::npos;
}

int countOccurrences(const string &text, const vector<string> &words) {
    int cnt = 0;
    string tl = toLower(text);
    for (auto &w : words) {
        size_t pos = 0;
        string lw = toLower(w);
        // count overlapping occurrences naively
        while ((pos = tl.find(lw, pos)) != string::npos) {
            // ensure crude word boundary (characters around not letter/digit)
            bool leftOk = (pos == 0) || !isalnum(tl[pos-1]);
            bool rightOk = (pos + lw.size() >= tl.size()) || !isalnum(tl[pos + lw.size()]);
            if (leftOk && rightOk) cnt++;
            pos += lw.size();
        }
    }
    return cnt;
}

string currentTimestamp() {
    time_t now = time(nullptr);
    char buf[64];
    strftime(buf, sizeof(buf), "%Y-%m-%d %H:%M:%S", localtime(&now));
    return string(buf);
}

// Cross-platform open (file or URL)
void openResource(const string &pathOrUrl) {
#ifdef _WIN32
    string cmd = "start \"\" \"" + pathOrUrl + "\"";
#elif APPLE
    string cmd = "open \"" + pathOrUrl + "\"";
#else
    string cmd = "xdg-open \"" + pathOrUrl + "\"";
#endif
    // execute command (may fail in restricted env)
    int r = system(cmd.c_str());
    if (r != 0) {
        cout << "Unable to auto-open. Please open this link/file manually:\n" << pathOrUrl << "\n";
    }
}

// Save history entry
void saveHistory(const string &input, const string &emotion) {
    ofstream fout("emotion_history.txt", ios::app);
    if (!fout) return;
    fout << currentTimestamp() << " | " << emotion << " | " << input << "\n";
    fout.close();
}

// ---------------------------- Emotion Classifier ----------------------------

enum Emotion { HAPPY, SAD, ANGRY, CALM, SURPRISE, FEAR, NEUTRAL };

string emotionName(Emotion e) {
    switch (e) {
        case HAPPY: return "Happy";
        case SAD: return "Sad";
        case ANGRY: return "Angry";
        case CALM: return "Calm/Relaxed";
        case SURPRISE: return "Surprise";
        case FEAR: return "Fear/Anxiety";
        default: return "Neutral";
    }
}

Emotion classifyEmotionRuleBased(const string &input) {
    string text = input;
    string tl = toLower(text);

    // keyword lists (simple and extendable)
    vector<string> happyWords = {"happy","joy","love","awesome","great","wonderful","yay","yippee","delighted","glad","amazing","cheerful","excited","smile","smiling"};
    vector<string> sadWords = {"sad","unhappy","depressed","sorrow","cry","crying","tears","lonely","miserable","upset","down","hurt"};
    vector<string> angryWords = {"angry","mad","furious","hate","annoyed","pissed","irritated","rage","screw","damn","stupid","idiot"};
    vector<string> calmWords = {"calm","relax","relaxed","peace","smooth","chill","gentle","soothing","calmly","serene"};
    vector<string> surpriseWords = {"wow","surprise","surprised","shocked","oh my","whoa","unbelievable","wait","what?","what"};
    vector<string> fearWords = {"scared","afraid","fear","terrified","panic","worried","anxious","anxiety","nervous","danger"};

    // emoticons / expressive tokens
    vector<string> happyEmo = {":)",":-)",";)",":D",":-D","^_^"};
    vector<string> sadEmo = {":(",";-;",":-("};
    vector<string> angryEmo = {">:(","(╯°□°）╯︵ ┻━┻"};
    vector<string> exclamationWords = {"!"};

    // scoring buckets
    map<Emotion,int> score;
    for (int i=HAPPY;i<=NEUTRAL;i++) score[(Emotion)i] = 0;

    // Count keyword occurrences
    score[HAPPY] += countOccurrences(text, happyWords) * 3;
    score[SAD]   += countOccurrences(text, sadWords) * 3;
    score[ANGRY] += countOccurrences(text, angryWords) * 4;
    score[CALM]  += countOccurrences(text, calmWords) * 2;
    score[SURPRISE] += countOccurrences(text, surpriseWords) * 3;
    score[FEAR]  += countOccurrences(text, fearWords) * 3;

    // emoticons
    for (auto &e : happyEmo) if (tl.find(e) != string::npos) score[HAPPY] += 5;
    for (auto &e : sadEmo) if (tl.find(e) != string::npos) score[SAD] += 5;
    for (auto &e : angryEmo) if (tl.find(e) != string::npos) score[ANGRY] += 6;

    // punctuation heuristics
    int exCount = 0;
    for (char c : text) if (c == '!') exCount++;
    if (exCount > 0) {
        // exclamation may indicate excitement or anger; check uppercase ratio
        score[HAPPY] += exCount * 2;
        score[ANGRY] += exCount * 2;
    }
    int qCount = 0;
    for (char c : text) if (c == '?') qCount++;
    if (qCount > 0) score[SURPRISE] += qCount * 2;

    // uppercase intensity (shouting)
    int upper=0, letters=0;
    for (char c : text) {
        if (isalpha((unsigned char)c)) {
            letters++;
            if (isupper((unsigned char)c)) upper++;
        }
    }
    if (letters>0 && upper * 2 > letters) {
        // lot of uppercase letters - likely anger/excitement
        score[ANGRY] += 6;
    }

    // length & negativity heuristics
    // presence of words like "not", "never" with happy words reduces happy score
    if (containsWord(text, "not") || containsWord(text, "never")) {
        // if happy words exist with negation, lower happy points
        if (countOccurrences(text, happyWords) > 0) score[HAPPY] -= 4;
    }

    // fallback: if all scores zero -> neutral
    int totalScore = 0;
    for (auto &p : score) totalScore += max(0, p.second);

    if (totalScore == 0) return NEUTRAL;

    // select max score emotion
    Emotion best = NEUTRAL;
    int bestScore = -999999;
    for (auto &p : score) {
        if (p.second > bestScore) {
            bestScore = p.second;
            best = p.first;
        }
    }

    // small tie-breaker heuristics: if both happy and angry similar and many exclamations -> Happy
    if (best == ANGRY && score[HAPPY] >= bestScore - 1 && exCount > 0) {
        best = HAPPY;
    }

    return best;
}

// ---------------------------- Music Library & Mapping ----------------------------

// For demo we provide 3 sample tracks per emotion (YouTube links or local file paths).
// You can replace these with your own local file paths (absolute or relative).
map<Emotion, vector<string>> playlistForEmotion() {
    map<Emotion, vector<string>> m;
    m[HAPPY] = {
        "https://www.youtube.com/watch?v=ZbZSe6N_BXs", // example: "Happy" - Pharrell (demo link)
        "https://www.youtube.com/watch?v=1z6Gb3v7y6k",
        "https://www.youtube.com/watch?v=2Vv-BfVoq4g"
    };
    m[SAD] = {
        "https://www.youtube.com/watch?v=ANR5Ykq2QFI",
        "https://www.youtube.com/watch?v=Ho32Oh6b4jc",
        "https://www.youtube.com/watch?v=RB-RcX5DS5A"
    };
    m[ANGRY] = {
        "https://www.youtube.com/watch?v=fJ9rUzIMcZQ",
        "https://www.youtube.com/watch?v=SDTZ7iX4vTQ",
        "https://www.youtube.com/watch?v=kXYiU_JCYtU"
    };
    m[CALM] = {
        "https://www.youtube.com/watch?v=2OEL4P1Rz04",
        "https://www.youtube.com/watch?v=1ZYbU82GVz4",
        "https://www.youtube.com/watch?v=1_1D5cD4q0M"
    };
    m[SURPRISE] = {
        "https://www.youtube.com/watch?v=1w7OgIMMRc4",
        "https://www.youtube.com/watch?v=6vYnasXoSxk",
        "https://www.youtube.com/watch?v=3JWTaaS7LdU"
    };
    m[FEAR] = {
        "https://www.youtube.com/watch?v=J2X5mJ3HDYE",
        "https://www.youtube.com/watch?v=9bZkp7q19f0",
        "https://www.youtube.com/watch?v=QH2-TGUlwu4"
    };
    m[NEUTRAL] = {
        "https://www.youtube.com/watch?v=2Vv-BfVoq4g",
        "https://www.youtube.com/watch?v=YQHsXMglC9A",
        "https://www.youtube.com/watch?v=3JZ4pnNtyxQ"
    };
    return m;
}

// ---------------------------- UI & Main ----------------------------

void printDivider() {
    cout << "------------------------------------------------------\n";
}

void showRecommendations(Emotion e, const map<Emotion, vector<string>> &library) {
    cout << "\nRecommended playlist for emotion: " << emotionName(e) << "\n";
    printDivider();
    auto it = library.find(e);
    if (it == library.end() || it->second.empty()) {
        cout << "No playlist found for this emotion.\n";
        return;
    }
    for (size_t i = 0; i < it->second.size(); ++i) {
        cout << (i+1) << ". " << it->second[i] << "\n";
    }
}

int main() {
    cout << "================ HEMP - Human Emotion Music Player ================\n\n";
    cout << "Instructions:\n";
    cout << "- Type a short sentence or the transcript of what you said.\n";
    cout << "- The program will detect emotion and recommend music.\n";
    cout << "- You may choose to open the top recommendation in your browser.\n\n";

    string input;
    cout << "Enter your sentence (press Enter when done):\n";
    getline(cin, input);
    if (input.empty()) {
        cout << "No input provided. Exiting.\n";
        return 0;
    }

    Emotion e = classifyEmotionRuleBased(input);
    cout << "\nDetected Emotion: " << emotionName(e) << "\n";

    // Save history
    saveHistory(input, emotionName(e));

    // Show suggestions
    auto library = playlistForEmotion();
    showRecommendations(e, library);

    // Options to user
    cout << "\nOptions:\n";
    cout << "1. Open top recommendation now\n";
    cout << "2. Show all recommendations (already shown)\n";
    cout << "3. Save recommendations to file\n";
    cout << "4. Exit\n";
    cout << "Enter choice (1-4): ";
    int ch;
    if (!(cin >> ch)) {
        cout << "Invalid input. Exiting.\n";
        return 0;
    }

    if (ch == 1) {
        auto &vec = library[e];
        if (!vec.empty()) {
            cout << "Opening: " << vec[0] << "\n";
            openResource(vec[0]);
        } else {
            cout << "No resource to open.\n";
        }
    } else if (ch == 3) {
        // Save to file
        ofstream fout("recommended_playlist.txt", ios::trunc);
        fout << "HEMP Recommendations - " << currentTimestamp() << "\n";
        fout << "Input: " << input << "\n";
        fout << "Detected Emotion: " << emotionName(e) << "\n\n";
        auto &vec = library[e];
        for (size_t i=0;i<vec.size();++i) fout << (i+1) << ". " << vec[i] << "\n";
        fout.close();
        cout << "Saved recommendations to recommended_playlist.txt\n";
    } else {
        cout << "Exit selected.\n";
    }

    cout << "\nThank you for using HEMP. (Emotion saved to emotion_history.txt)\n";
    return 0;
}