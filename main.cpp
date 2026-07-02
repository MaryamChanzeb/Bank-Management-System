#include <string>
#include <vector>
#include <queue>
#include <stack>
#include <iostream>
#include <iomanip>
#include <list>
#include <algorithm>
#include <ctime>
#pragma once
#include <fstream>
#include <sstream>
#include <limits>
using namespace std;
// ANSI color codes

const string RED = "\033[31m";

const string YELLOW = "\033[33m";

const string GREEN = "\033[32m";

const string BLUE = "\033[34m";

const string RESET = "\033[0m";

const string CYAN = "\033[36m";

const string MAGENTA = "\033[35m";
// Simple transaction record
struct Transaction {
    string type; // Deposit, Withdraw, Transfer, Interest, PIN Change
    double amount;
    string note; // target acc, remarks
};

enum class AccountType { Normal = 0, Student = 1 };

static inline string accountTypeToString(AccountType t) {
    return (t == AccountType::Student) ? "STUDENT" : "NORMAL";
}
static inline AccountType accountTypeFromString(const string& s) {
    if (s == "STUDENT" || s == "1") return AccountType::Student;
    return AccountType::Normal;
}

class Account {
private:
    int accountNumber;
    string name;
    double balance;
    int pinHash; // naive hashed PIN for demo 
    bool closed;
    string username;
    int passwordHash;
    string email;
    bool emailAlertsEnabled = false;
    bool twoFactorEnabled;  // Two-Factor Authentication flag
    bool atmActive = true;
    AccountType type = AccountType::Normal;

    // DSA structures
    vector<Transaction> transactions; // history
    stack<double> lastWithdraws;      // optional: undo capability
    vector<int> beneficiaries;

    // Student-account limits (Pakistan-style demo)
    static constexpr double STUDENT_MAX_BALANCE = 2000000.0;     // 2,000,000 PKR
    static constexpr double STUDENT_DAILY_WITHDRAW_LIMIT = 50000.0; // 50,000 PKR/day
    static constexpr double STUDENT_DAILY_TRANSFER_LIMIT = 50000.0; // 50,000 PKR/day

    // Daily tracking for student account
    time_t lastLimitReset = 0;
    double dailyWithdrawn = 0.0;
    double dailyTransferred = 0.0;

    static int hashPin(int pin) {
        return (pin * 1315423911) ^ 0x5bd1e995;
    }

    static string formatAmount(double amt) {
        char buf[64];
        snprintf(buf, sizeof(buf), "%.2f", amt);
        return string(buf);
    }

    // FIX 1: replace localtime() usage with localtime_s (MSVC-safe)
// replace your resetDailyIfNewDay() with this:

    void resetDailyIfNewDay() {
        time_t now = time(nullptr);

        tm a{};
        tm b{};

        localtime_s(&a, &now);

        if (lastLimitReset == 0) {
            lastLimitReset = now;
            dailyWithdrawn = 0.0;
            dailyTransferred = 0.0;
            return;
        }

        localtime_s(&b, &lastLimitReset);

        if (a.tm_year != b.tm_year || a.tm_yday != b.tm_yday) {
            lastLimitReset = now;
            dailyWithdrawn = 0.0;
            dailyTransferred = 0.0;
        }
    }


    bool wouldExceedStudentMaxBalance(double delta) const {
        if (type != AccountType::Student) return false;
        return (balance + delta) > STUDENT_MAX_BALANCE;
    }

public:
    Account()
        : accountNumber(0), name(""), balance(0.0), pinHash(0), closed(false), username(""), passwordHash(0), email(""), emailAlertsEnabled(false), twoFactorEnabled(false), atmActive(true), type(AccountType::Normal) {
    }

    Account(int acc, const string& n, double bal, int pin, const string& user, const string& pw, AccountType t) : accountNumber(acc), name(n), balance(0.0), pinHash(hashPin(pin)), closed(false), username(user), passwordHash(hashPassword(pw)), email(""), emailAlertsEnabled(false), twoFactorEnabled(false), atmActive(true), type(t) {
        // Use deposit to enforce limits on initial balance
        deposit(bal, "Initial");
    }

    static int hashPassword(const string& pw) {
        int h = 0;
        for (char c : pw) h = h * 31 + c;
        return h ^ 0x5bd1e995;
    }

    // 2FA (FIX: was missing in your pasted version)
    void setTwoFactorEnabled(bool enabled) { twoFactorEnabled = enabled; }
    bool isTwoFactorEnabled() const { return twoFactorEnabled; }

    // ATM activation
    void setAtmActive(bool active) { atmActive = active; }

    bool verifyPassword(const string& pw) const { return passwordHash == hashPassword(pw); }

    // getters
    int getAccountNumber() const { return accountNumber; }
    const string& getName() const { return name; }
    double getBalance() const { return balance; }
    bool isClosed() const { return closed; }
    const string& getUsername() const { return username; }
    bool isAtmActive() const { return atmActive; }
    AccountType getAccountType() const { return type; }
    bool setAccountType(AccountType t) { type = t; return true; }   // optional
    bool setUsernameSafe(const string& u) { return changeUsername(u); }
    bool updatePinDirect(int oldPin, int newPin) { return changePin(oldPin, newPin); } // optional wrapper

    // Beneficiary management
    void addBeneficiary(int accNo) {
        if (find(beneficiaries.begin(), beneficiaries.end(), accNo) == beneficiaries.end())
            beneficiaries.push_back(accNo);
    }

    void removeBeneficiary(int accNo) {
        beneficiaries.erase(remove(beneficiaries.begin(), beneficiaries.end(), accNo), beneficiaries.end());
    }

    const vector<int>& getBeneficiaries() const { return beneficiaries; }

    // Email management
    void setEmail(const string& e) { email = e; }
    const string& getEmail() const { return email; }
    void setEmailAlertsEnabled(bool enabled) { emailAlertsEnabled = enabled; }
    bool isEmailAlertsEnabled() const { return emailAlertsEnabled; }

    // Change password
    bool changePassword(const string& oldpw, const string& newpw) {
        if (!verifyPassword(oldpw)) return false;
        passwordHash = hashPassword(newpw);
        return true;
    }

    // Change name
    void changeName(const string& newName) {
        name = newName;
    }

    // authentication
    bool verifyPin(int pin) const { return pinHash == hashPin(pin); }

    // pin change
    bool changePin(int oldPin, int newPin) {
        if (!verifyPin(oldPin)) return false;
        pinHash = hashPin(newPin);
        transactions.push_back({ "PIN Change", 0.0, "PIN updated" });
        return true;
    }

    // Method to change the username
    bool changeUsername(const string& newUsername) {
        if (newUsername.empty()) return false;
        username = newUsername;
        return true;
    }

    // deposit
    bool deposit(double amount, const string& note = "") {
        if (closed || amount <= 0) return false;

        if (wouldExceedStudentMaxBalance(amount)) return false;

        balance += amount;
        transactions.push_back({ "Deposit", amount, note });
        return true;
    }

    // withdraw
    bool withdraw(double amount, const string& note = "") {
        if (closed || amount <= 0 || amount > balance) return false;

        if (type == AccountType::Student) {
            resetDailyIfNewDay();
            if (dailyWithdrawn + amount > STUDENT_DAILY_WITHDRAW_LIMIT) return false;
        }

        balance -= amount;
        transactions.push_back({ "Withdraw", amount, note });
        lastWithdraws.push(amount);

        if (type == AccountType::Student) dailyWithdrawn += amount;

        return true;
    }

    // undo last withdraw (optional stack usage)
    bool undoLastWithdraw() {
        if (lastWithdraws.empty()) return false;
        double amt = lastWithdraws.top();
        lastWithdraws.pop();

        if (wouldExceedStudentMaxBalance(amt)) return false;

        balance += amt;
        transactions.push_back({ "Undo Withdraw", amt, "Undo last" });
        return true;
    }

    // transfer out
    bool transferTo(Account& target, double amount) {
        if (closed || target.closed) return false;
        if (amount <= 0) return false;

        if (type == AccountType::Student) {
            resetDailyIfNewDay();
            if (dailyTransferred + amount > STUDENT_DAILY_TRANSFER_LIMIT) return false;
        }

        if (target.type == AccountType::Student) {
            if (target.balance + amount > STUDENT_MAX_BALANCE) return false;
        }

        if (!withdraw(amount, "To:" + to_string(target.accountNumber))) return false;
        if (!target.deposit(amount, "From:" + to_string(accountNumber))) {
            // rollback if target deposit fails
            deposit(amount, "Rollback transfer");
            return false;
        }

        transactions.push_back({ "Transfer", amount, "To:" + to_string(target.getAccountNumber()) });

        if (type == AccountType::Student) dailyTransferred += amount;

        return true;
    }

    // interest
    void applyInterest(double ratePercent) {
        if (closed) return;
        if (type == AccountType::Student) return; // restriction: no interest on student account (demo)

        double interest = balance * (ratePercent / 100.0);
        if (interest <= 0) return;

        balance += interest;
        transactions.push_back({ "Interest", interest, to_string(ratePercent) + "%" });
    }

    void close() { closed = true; }


    // serialization
     // accountNumber|name|balance|pinHash|closed|username|passwordHash|type|txn_count|[type,amount,note]...|BENEFICIARIES|bcount|...|EMAIL|...|EMAILALERTS|0/1
    string serialize() const {
        string s;
        s.reserve(256);
        s += to_string(accountNumber);
        s += '|'; s += name;
        s += '|'; s += formatAmount(balance);
        s += '|'; s += to_string(pinHash);
        s += '|'; s += (closed ? "1" : "0");
        s += '|'; s += username;
        s += '|'; s += to_string(passwordHash);
        s += '|'; s += accountTypeToString(type);
        s += '|'; s += to_string(transactions.size());

        for (const auto& t : transactions) {
            s += '|'; s += t.type;
            s += '|'; s += formatAmount(t.amount);
            s += '|'; s += t.note;
        }

        s += "|BENEFICIARIES";
        s += "|" + to_string(beneficiaries.size());
        for (int b : beneficiaries) s += "|" + to_string(b);

        s += "|EMAIL|" + email;
        s += "|EMAILALERTS|" + to_string(emailAlertsEnabled ? 1 : 0);

        // Keep flags for future (optional)
        s += "|ATM|" + to_string(atmActive ? 1 : 0);
        s += "|2FA|" + to_string(twoFactorEnabled ? 1 : 0);

        return s;
    }

    static bool deserialize(const string& line, Account& out) {
        vector<string> parts;
        parts.reserve(64);

        string cur;
        for (char c : line) {
            if (c == '|') { parts.push_back(cur); cur.clear(); }
            else cur.push_back(c);
        }
        parts.push_back(cur);

        // Need at least fixed fields
        // acc|name|bal|pinHash|closed|username|pwHash|type|txnCount
        if (parts.size() < 9) return false;

        try {
            int idx = 0;

            out.accountNumber = stoi(parts[idx++]);
            out.name = parts[idx++];
            out.balance = stod(parts[idx++]);
            out.pinHash = stoi(parts[idx++]);

            string clStr = parts[idx++];
            out.closed = (clStr == "1" || clStr == "true");

            out.username = parts[idx++];
            out.passwordHash = stoi(parts[idx++]);

            out.type = accountTypeFromString(parts[idx++]);

            int txnCount = stoi(parts[idx++]);
            out.transactions.clear();
            out.lastWithdraws = stack<double>();
            out.beneficiaries.clear();

            for (int i = 0; i < txnCount && idx + 2 < (int)parts.size(); ++i) {
                string ttype = parts[idx++];
                double amount = stod(parts[idx++]);
                string note = parts[idx++];
                out.transactions.push_back({ ttype, amount, note });
            }

            // defaults for newer fields
            out.email = "";
            out.emailAlertsEnabled = false;
            out.atmActive = true;
            out.twoFactorEnabled = false;

            // parse tagged extras
            while (idx < (int)parts.size()) {
                const string& tag = parts[idx++];

                if (tag == "BENEFICIARIES") {
                    if (idx >= (int)parts.size()) break;
                    int bcount = stoi(parts[idx++]);
                    out.beneficiaries.clear();
                    for (int i = 0; i < bcount && idx < (int)parts.size(); ++i) {
                        out.beneficiaries.push_back(stoi(parts[idx++]));
                    }
                }
                else if (tag == "EMAIL") {
                    out.email = (idx < (int)parts.size()) ? parts[idx++] : "";
                }
                else if (tag == "EMAILALERTS") {
                    out.emailAlertsEnabled = (idx < (int)parts.size() && parts[idx] == "1");
                    if (idx < (int)parts.size()) idx++;
                }
                else if (tag == "ATM") {
                    out.atmActive = (idx < (int)parts.size() && parts[idx] == "1");
                    if (idx < (int)parts.size()) idx++;
                }
                else if (tag == "2FA") {
                    out.twoFactorEnabled = (idx < (int)parts.size() && parts[idx] == "1");
                    if (idx < (int)parts.size()) idx++;
                }
                else {
                    // unknown tag -> stop to avoid mis-parse
                    break;
                }
            }

            // reset daily counters
            out.lastLimitReset = 0;
            out.dailyWithdrawn = 0.0;
            out.dailyTransferred = 0.0;

            return true;
        }
        catch (...) {
            return false;
        }
    }

    // print mini statement (queue behavior simulated by reading last N)
    void printMiniStatement(size_t lastN = 5) const {
        size_t start = transactions.size() > lastN ? transactions.size() - lastN : 0;
        cout << "Mini Statement for " << accountNumber << " (" << name << ") [" << accountTypeToString(type) << "]\n";
        for (size_t i = start; i < transactions.size(); ++i) {
            const auto& t = transactions[i];
            cout << " - " << t.type << ": " << t.amount << " | " << t.note << "\n";
        }
    }
};

// Utility searching algorithms
namespace Search {
    inline static int linearSearchByAcc(const vector<Account>& accounts, int accNo) {
        for (size_t i = 0; i < accounts.size(); ++i) {
            if (accounts[i].getAccountNumber() == accNo) return (int)i;
        }
        return -1;
    }

    inline static int binarySearchByAcc(const vector<Account>& accounts, int accNo) {
        int l = 0, r = (int)accounts.size() - 1;
        while (l <= r) {
            int mid = l + (r - l) / 2;
            int cur = accounts[mid].getAccountNumber();
            if (cur == accNo) return mid;
            else if (cur < accNo) l = mid + 1;
            else r = mid - 1;
        }
        return -1;
    }
}

struct ATMRequest {
    int accountNo = 0;
    string action;      // "LOCK" or "UNLOCK"
    string date;
    string time;
    bool processed = false;  // admin handled?
    bool approved = false;   // if processed, was it approved?
    bool notified = false;   // user has seen the result (for login notifications)
};

// request file manager
class RequestManager {
private:
    string filePath;

public:
    explicit RequestManager(const string& path) : filePath(path) {}

    bool load(vector<ATMRequest>& out) {
        ifstream in(filePath);
        if (!in.is_open()) return true;

        string line;
        while (getline(in, line)) {
            if (line.empty()) continue;

            stringstream ss(line);
            string token;

            ATMRequest r;

            getline(ss, token, '|'); r.accountNo = stoi(token);
            getline(ss, r.action, '|');
            getline(ss, r.date, '|');
            getline(ss, r.time, '|');

            getline(ss, token, '|'); r.processed = (token == "1");
            getline(ss, token, '|'); r.approved = (token == "1");

            // NEW (optional field for backward compatibility)
            if (getline(ss, token, '|')) {
                r.notified = (token == "1");
            }
            else {
                r.notified = false;
            }

            out.push_back(r);
        }
        return true;
    }

    bool save(const vector<ATMRequest>& reqs) {
        ofstream out(filePath, ios::trunc);
        if (!out.is_open()) return false;

        for (const auto& r : reqs) {
            out << r.accountNo << "|"
                << r.action << "|"
                << r.date << "|"
                << r.time << "|"
                << (r.processed ? "1" : "0") << "|"
                << (r.approved ? "1" : "0") << "|"
                << (r.notified ? "1" : "0")
                << "\n";
        }
        return true;
    }
};

// Forward declarations (must be before Bank uses them)
static inline string nowDateStr();
static inline string nowTimeStr();

class Bank {
private:
    vector<Account> accounts;               // primary storage
    list<Account> closedAccountsArchive;    // optional archive
    bool atmActive = true;
    vector<ATMRequest> atmRequests;
    vector<ATMRequest> atmRequestHistory;

public:

    // Create new account
    bool createAccount(int accNo, const string& name, double initialDeposit, int pin, const string& username, const string& password, AccountType type) {
        for (const auto& a : accounts) {
            if (a.getAccountNumber() == accNo || a.getUsername() == username) return false;
        }
        accounts.emplace_back(accNo, name, initialDeposit, pin, username, password, type);
        return true;
    }

    void addLoadedAccount(const Account& acc) {
        accounts.push_back(acc);
    }

    int authenticateUser(const string& username, const string& password) {
        for (size_t i = 0; i < accounts.size(); ++i) {
            if (accounts[i].getUsername() == username && accounts[i].verifyPassword(password)) {
                return static_cast<int>(i);
            }
        }
        return -1;
    }

    // Close account
    bool closeAccount(int accNo) {

        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx == -1) return false;
        accounts[idx].close();
        closedAccountsArchive.push_back(accounts[idx]);
        accounts.erase(accounts.begin() + idx);
        return true;
    }

    // Deposit
    bool deposit(int accNo, double amount) {
        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx == -1) return false;
        return accounts[idx].deposit(amount);
    }

    // Withdraw
    bool withdraw(int accNo, double amount) {

        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx == -1) return false;
        return accounts[idx].withdraw(amount);
    }

    // Balance inquiry
    bool printBalance(int accNo) const {
        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx == -1) return false;
        const Account& a = accounts[idx];
        cout << "Account: " << a.getAccountNumber()
            << ", Name: " << a.getName()
            << ", Type: " << accountTypeToString(a.getAccountType())
            << ", Balance: " << a.getBalance() << "\n";
        return true;
    }

    // Apply interest to all accounts
    void applyInterest(double ratePercent) {

        for (auto& a : accounts) a.applyInterest(ratePercent);
    }

    // Sorting for admin reports
    void sortByBalance() {
        system("cls");
        sort(accounts.begin(), accounts.end(), [](const Account& a, const Account& b) {
            return a.getBalance() < b.getBalance();
            });
    }
    void sortByName() {
        system("cls");
        sort(accounts.begin(), accounts.end(), [](const Account& a, const Account& b) {
            return a.getName() < b.getName();
            });
    }
    void sortByAccountNumber() {
        system("cls");
        sort(accounts.begin(), accounts.end(), [](const Account& a, const Account& b) {
            return a.getAccountNumber() < b.getAccountNumber();
            });
    }

    // Print all accounts
    void printAll() const {
        system("cls");
        cout << "==== All Accounts ====\n";
        for (const auto& a : accounts) {
            cout << a.getAccountNumber()
                << " | " << a.getName()
                << " | " << a.getBalance()
                << " | " << accountTypeToString(a.getAccountType())
                << " | ATM Status: " << (a.isAtmActive() ? "Active" : "Locked") << "\n";
        }
        
    }

    // Lock account method
    void lockAccount(int accNo) {
        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx != -1) {
            // Lock the specific account's ATM
            accounts[idx].setAtmActive(false);  // Lock the specific account's ATM
            cout << "Account " << accNo << " is now locked.\n";
        }
        else {
            cout << "Account not found.\n";
        }
    }

    // Activate account method
    void activateAccount(int accNo) {
        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx != -1) {
            // Activate the specific account's ATM
            accounts[idx].setAtmActive(true);  // Unlock the specific account's ATM
            cout << "Account " << accNo << " is now active.\n";
        }
        else {
            cout << "Account not found.\n";
        }
    }

    // Access for ATM
    vector<Account>& getAccounts() { return accounts; }
    const vector<Account>& getAccounts() const { return accounts; }

    vector<ATMRequest>& getAtmRequests() { return atmRequests; }
    const vector<ATMRequest>& getAtmRequests() const { return atmRequests; }
    vector<ATMRequest>& getAtmRequestHistory() { return atmRequestHistory; }
    const vector<ATMRequest>& getAtmRequestHistory() const { return atmRequestHistory; }


    bool hasPendingAtmRequest(int accNo) const {
        for (const auto& r : atmRequests) {
            if (r.accountNo == accNo && !r.processed) return true;
        }
        return false;
    }

    bool submitAtmRequest(int accNo, const string& action) {
        // do not allow multiple pending requests for same account
        if (hasPendingAtmRequest(accNo)) return false;

        ATMRequest r;
        r.accountNo = accNo;
        r.action = action;
        r.date = nowDateStr();
        r.time = nowTimeStr();
        r.processed = false;
        r.approved = false;

        atmRequests.push_back(r);
        return true;
    }

    bool processAtmRequest(size_t reqIndex, bool approve) {
        if (reqIndex >= atmRequests.size()) return false;

        ATMRequest r = atmRequests[reqIndex]; // copy from pending
        if (r.processed) return false;

        // mark processed
        r.processed = true;
        r.approved = approve;
        r.notified = false;

        // Apply action if approved
        if (approve) {
            int idx = Search::linearSearchByAcc(accounts, r.accountNo);
            if (idx == -1) return false;

            if (r.action == "LOCK") accounts[idx].setAtmActive(false);
            else if (r.action == "UNLOCK") accounts[idx].setAtmActive(true);
        }

        // Move to HISTORY and remove from PENDING
        atmRequestHistory.push_back(r);
        atmRequests.erase(atmRequests.begin() + reqIndex);

        return true;
    }
};

// ADD THIS (anywhere above class ATM / menus) — receipt helpers

static inline string nowDateStr() {
    time_t t = time(nullptr);
    tm tm{};
    localtime_s(&tm, &t);
    char buf[32];
    snprintf(buf, sizeof(buf), "%04d-%02d-%02d", tm.tm_year + 1900, tm.tm_mon + 1, tm.tm_mday);
    return buf;
}

static inline string nowTimeStr() {
    time_t t = time(nullptr);
    tm tm{};
    localtime_s(&tm, &t);
    char buf[32];
    snprintf(buf, sizeof(buf), "%02d:%02d:%02d", tm.tm_hour, tm.tm_min, tm.tm_sec);
    return buf;
}

static inline void printReceiptPage(
    const string& title,
    const Account* sender,
    const Account* receiver,
    double amount,
    const string& note = ""
) {
    system("cls");

    cout << "=============================================\n";
    cout <<CYAN<< "              TRANSACTION RECEIPT            \n"<<RESET;
   cout << "=============================================\n";
    cout << "Title      : " << title << "\n";
    cout << "Date       : " << nowDateStr() << "\n";
    cout << "Time       : " << nowTimeStr() << "\n";
    cout << "Amount     : " << fixed << setprecision(2) << amount << "\n";
    if (!note.empty()) cout << "Note       : " << note << "\n";
    cout << "---------------------------------------------\n";

    if (sender) {
        cout << "Sender Name: " << sender->getName() << "\n";
        cout << "Sender Acc : " << sender->getAccountNumber() << "\n";
        cout << "Sender Type: " << accountTypeToString(sender->getAccountType()) << "\n";
    }
    else {
        cout << "Sender     : N/A\n";
    }

    cout << "---------------------------------------------\n";

    if (receiver) {
        cout << "Beneficiary Name: " << receiver->getName() << "\n";
        cout << "Send To Acc     : " << receiver->getAccountNumber() << "\n";
        cout << "Receiver Type   : " << accountTypeToString(receiver->getAccountType()) << "\n";
    }
    else {
        cout << "Beneficiary Name: N/A\n";
        cout << "Send To Acc     : N/A\n";
    }

    cout << "---------------------------------------------\n";
    if (sender) cout << "New Balance: " << fixed << setprecision(2) << sender->getBalance() << "\n";
    cout << "=============================================\n";
    system("pause");
}

class ATM {
private:
    Account& account;
    Bank& bank;
    queue<Transaction> sessionLog; // FIFO for mini-statement during session
    Account* current = nullptr;

public:
    ATM(Bank& b, Account& a) : bank(b), account(a) {}


    // Authenticate by accNo and pin
    bool authenticate(int accNo, int pin) {
        system("cls");
        auto& accounts = bank.getAccounts();
        int idx = Search::linearSearchByAcc(accounts, accNo);
        if (idx == -1) return false;
        // after finding idx
        if (!accounts[idx].isAtmActive()) {
            cout << "ATM is locked for this account. Contact admin.\n";
            return false;
        }
        if (!accounts[idx].verifyPin(pin)) return false;
        current = &accounts[idx];
        while (!sessionLog.empty()) sessionLog.pop();
        return true;
    }

    void logout() {
        system("cls");
        current = nullptr; while (!sessionLog.empty()) sessionLog.pop();
    }
    bool isLoggedIn() const { return current != nullptr; }

    bool changePin(int oldPin, int newPin) {
        system("cls");
        if (!current) return false;
        bool ok = current->changePin(oldPin, newPin);
        if (ok) sessionLog.push({ "PIN Change", 0.0, "" });
        return ok;
    }

    // UPDATE ATM methods — show receipt page ONLY on success

    bool withdraw(double amount) {
        system("cls");
        if (!current) return false;
        bool ok = current->withdraw(amount);
        if (ok) {
            sessionLog.push({ "Withdraw", amount, "" });
            printReceiptPage("WITHDRAW SUCCESS", current, nullptr, amount, "Cash Withdraw");
        }
        return ok;
    }

    bool deposit(double amount) {
        system("cls");
        if (!current) return false;
        bool ok = current->deposit(amount);
        if (ok) {
            sessionLog.push({ "Deposit", amount, "" });
            printReceiptPage("DEPOSIT SUCCESS", current, nullptr, amount, "Cash Deposit");
        }
        return ok;
    }

    bool transfer(int targetAccNo, double amount) {
        system("cls");
        if (!current) return false;

        auto& accounts = bank.getAccounts();
        int idx = Search::linearSearchByAcc(accounts, targetAccNo);
        if (idx == -1) return false;

        Account* receiver = &accounts[idx];
        bool ok = current->transferTo(*receiver, amount);

        if (ok) {
            sessionLog.push({ "Transfer", amount, "To:" + to_string(targetAccNo) });

            // Optional: beneficiary label (only if target is in sender beneficiaries list)
            bool isBenef = false;
            for (int b : current->getBeneficiaries()) {
                if (b == targetAccNo) { isBenef = true; break; }
            }
            string note = isBenef ? "Beneficiary Transfer" : "Transfer";
            printReceiptPage("TRANSFER SUCCESS", current, receiver, amount, note);
        }
        return ok;
    }
    void printBalance() const {
        system("cls");
        if (!current) { cout << "Not authenticated.\n"; return; }
        cout << "Balance: " << current->getBalance() << "\n";
    }

    void printSessionMiniStatement(size_t maxItems = 5) {
        system("cls");
        cout << "Session Mini Statement\n";
        // Dump FIFO up to maxItems
        queue<Transaction> tmp = sessionLog;
        size_t count = 0;
        while (!tmp.empty() && count < maxItems) {
            const auto& t = tmp.front();
            cout << " - " << t.type << ": " << t.amount << " " << t.note << "\n";
            tmp.pop();
            ++count;
        }
    }
};

class FileManager {
private:
    string filePath;
public:
    explicit FileManager(const string& path) : filePath(path) {}

    // Load accounts from file into bank
    bool load(Bank& bank) {
        ifstream in(filePath);
        if (!in.is_open()) {
            cout << "No existing data file. Starting fresh.\n";
            return true;
        }
        string line;
        while (getline(in, line)) {
            if (line.empty()) continue;
            Account acc;
            if (Account::deserialize(line, acc)) {
                bank.addLoadedAccount(acc);
            }
        }
        return true;
    }

    // Save accounts to file
    bool save(const Bank& bank) {
        ofstream out(filePath, ios::trunc);
        if (!out.is_open()) return false;
        for (const auto& a : bank.getAccounts()) {
            out << a.serialize() << "\n";
        }
        return true;
    }
};

// Helper safe input
template<typename T>
bool readValue(const char* prompt, T& out) {
    system("cls");
    cout << prompt;
    if (!(cin >> out)) {
        cin.clear();
        cin.ignore(numeric_limits<streamsize>::max(), '\n');
        return false;
    }
    return true;
}

static AccountType askAccountType() {
    int t = 0;
    cout << "Account Type? (1 = Student, 2 = Normal): ";
    cin >> t;
    if (t == 1) return AccountType::Student;
    return AccountType::Normal;
}

void adminMenu(Bank& bank, FileManager& fm, RequestManager& rmPending, RequestManager& rmHistory) { // Pass FileManager reference
    // system("cls");
    int choice = -1;
    system("cls");
    while (choice != 0) {
        //system("cls");
        cout << "\n-----------------------------";
        cout << CYAN << "\n=== Bank Admin Menu ===" << RESET;
            cout << "\n-----------------------------\n"
           <<CYAN << "1. Create Account\n"
            << "2. Deposit\n"
            << "3. Withdraw\n"
            << "4. Balance Inquiry\n"
            << "5. Close Account\n"
            << "6. Apply Interest to All\n"
            << "7. Sort by Balance\n"
            << "8. Sort by Name\n"
            << "9. Sort by Account Number\n"
            << "10. Print All Accounts\n"
            << "11. Lock ATM\n"
            << "12. Activate ATM\n"
            << "13. Process ATM Requests\n"
            << "14. View ATM Request History\n"
            << "0. Back\n"<<RESET;
        cout << "Enter choice: ";
        cin >> choice;
        if (!cin) { cin.clear(); cin.ignore(10000, '\n'); continue; }
        if (choice == 1) {
            int acc; string name, user, pw; double dep; int pin;
            AccountType type = askAccountType();
            cout << "Account No: "; cin >> acc;
            cout << "Name: "; cin >> name;
            cout << "Initial Deposit: "; cin >> dep;
            cout << "PIN: "; cin >> pin;
            cout << "Username: "; cin >> user;
            cout << "Password: "; cin >> pw;
            cout << (bank.createAccount(acc, name, dep, pin, user, pw, type) ? "Created.\n" : "Failed (duplicate/limits).\n");
            fm.save(bank); // Save after change
        }
        else if (choice == 2) {
            int acc; double amt;
            cout << "\n-----------------------------\n";
            cout << "Deposit Operation\n";
            cout << "-----------------------------\n";
            cout << "Account No: "; cin >> acc;
            cout << "Amount: "; cin >> amt;
            bool result = bank.deposit(acc, amt);
            if (result) {
                cout << "\nDeposit successful!\n";
            }
            else {
                cout << "\nDeposit failed. Please check account number and amount.\n";
            }
            fm.save(bank);
            cout << "-----------------------------\n";
            system("pause");
            system("cls");
        }

        else if (choice == 3) {
            int acc; double amt;
            cout << "\n-----------------------------";
            cout << "Withdraw Operation\n";
            cout << "-----------------------------";
            cout << "Account No: "; cin >> acc;
            cout << "Amount: "; cin >> amt;
            bool result = bank.withdraw(acc, amt);
            if (result) {
                cout << "\nWithdraw successful!\n";
            }
            else {
                cout << "\nWithdraw failed. Please check account number and amount.\n";
            }
            fm.save(bank);
            cout << "-----------------------------\n";
            system("pause");
            system("cls");

        }
        else if (choice == 4) {
            int acc; cout << "Acc: "; cin >> acc; if (!bank.printBalance(acc)) cout << "Not found.\n";
        }
        else if (choice == 5) { // Close Account
            int acc;
            cout << "\n-----------------------------\n";
            cout << "Close Account\n";
            cout << "-----------------------------\n";
            cout << "Account No: "; cin >> acc;
            bool result = bank.closeAccount(acc);
            if (result) {
                cout << "\nAccount closed successfully!\n";
            }
            else {
                cout << "\nAccount not found or already closed.\n";
            }
            fm.save(bank);
            cout << "-----------------------------\n";
            system("pause");
            system("cls");
        }
        else if (choice == 6) {
            double rate; cout << "Rate %: "; cin >> rate; bank.applyInterest(rate); cout << "Applied.\n";
            fm.save(bank);
        }
        else if (choice == 7) {
            bank.sortByBalance();
            cout << "Sorted by balance.\n";
            bank.printAll(); // Show sorted accounts
        }
        else if (choice == 8) {
            bank.sortByName();
            cout << "Sorted by name.\n";
            bank.printAll(); // Show sorted accounts
        }
        else if (choice == 9) {
            bank.sortByAccountNumber();
            cout << "Sorted by account no.\n";
            bank.printAll(); // Show sorted accounts
        }
        else if (choice == 10) { bank.printAll(); }
        if (choice == 11) {
            int acc;
            cout << "Enter account number to lock: ";
            cin >> acc;
            // Lock only the specific account
            bank.lockAccount(acc);
            fm.save(bank);
            system("pause");
        }
        else if (choice == 12) {
            int acc;
            cout << "Enter account number to activate: ";
            cin >> acc;
            // Activate only the specific account
            bank.activateAccount(acc);
            fm.save(bank);
            system("pause");
        }
        else if (choice == 13) {
            system("cls");
            auto& reqs = bank.getAtmRequests();

            cout << "==== Pending ATM Requests ====\n";
            int shown = 0;

            for (size_t i = 0; i < reqs.size(); ++i) {
                if (!reqs[i].processed) {
                    cout << "[" << i << "] "
                        << "Acc: " << reqs[i].accountNo
                        << " | Action: " << reqs[i].action
                        << " | Date: " << reqs[i].date
                        << " | Time: " << reqs[i].time
                        << "\n";
                    shown++;
                }
            }

            if (shown == 0) {
                cout << "No pending requests.\n";
                system("pause");
            }
            else {
                size_t idx;
                cout << "\nEnter request index to process: ";
                cin >> idx;

                cout << "1. Approve\n2. Reject\nChoice: ";
                int d; cin >> d;

                bool approve = (d == 1);
                if (bank.processAtmRequest(idx, approve)) {
                    cout << (approve ? "Approved and applied.\n" : "Rejected.\n");
                    fm.save(bank); // save account ATM status if changed
                }
                else {
                    cout << "Failed to process (invalid index or already processed).\n";
                }
                rmPending.save(bank.getAtmRequests());
                rmHistory.save(bank.getAtmRequestHistory());
                system("pause");
            }
        }
        else if (choice == 14) {
            system("cls");
            const auto& hist = bank.getAtmRequestHistory();

            cout << "==== ATM Request History (Processed) ====\n";
            if (hist.empty()) {
                cout << "No history.\n";
            }
            else {
                for (int i = (int)hist.size() - 1; i >= 0; --i) {
                    const auto& r = hist[i];
                    cout << "Acc: " << r.accountNo
                        << " | Action: " << r.action
                        << " | Date: " << r.date
                        << " | Time: " << r.time
                        << " | Result: " << (r.approved ? "APPROVED" : "REJECTED")
                        << "\n";
                }
            }
            system("pause");
        }
    }
}


void atmMenu(ATM& atm) {
    system("cls");
    int choice = -1;
    while (choice != 0) {
        cout << "\n-----------------------------";
        cout << CYAN << "\n=== ATM Menu ===" << RESET;
            cout << "\n-----------------------------\n"
           <<CYAN << "1. Authenticate\n"
            << "2. Change PIN\n"
            << "3. Deposit\n"
            << "4. Withdraw\n"
            << "5. Transfer\n"
            << "6. Balance Inquiry\n"
            << "7. Mini Statement\n"
            << "8. Logout\n"
            << "0. Back\n"<<RESET;
        cout << "Enter choice: ";
        cin >> choice;
        if (!cin) { cin.clear(); cin.ignore(10000, '\n'); continue; }
        if (choice == 1) {
            int acc, pin; cout << "Acc: "; cin >> acc; cout << "PIN: "; cin >> pin;
            cout << (atm.authenticate(acc, pin) ? "Authenticated.\n" : "Failed.\n");
        }
        else if (choice == 2) {
            int oldp, newp; cout << "Old PIN: "; cin >> oldp; cout << "New PIN: "; cin >> newp;
            cout << (atm.changePin(oldp, newp) ? "PIN changed.\n" : "Failed.\n");
        }
        else if (choice == 3) {
            double amt; cout << "Amount: "; cin >> amt; cout << (atm.deposit(amt) ? "Deposited.\n" : "Failed.\n");
        }
        else if (choice == 4) {
            double amt; cout << "Amount: "; cin >> amt; cout << (atm.withdraw(amt) ? "Withdrawn.\n" : "Failed.\n");
        }
        else if (choice == 5) {
            int target; double amt; cout << "Target Acc: "; cin >> target; cout << "Amount: "; cin >> amt;
            cout << (atm.transfer(target, amt) ? "Transferred.\n" : "Failed.\n");
        }
        else if (choice == 6) { atm.printBalance(); }
        else if (choice == 7) { atm.printSessionMiniStatement(); }
        else if (choice == 8) { atm.logout(); cout << "Logged out.\n"; }
    }
}

void bankingMenu(Bank& bank, Account& account, FileManager& fm, RequestManager& rmPending, RequestManager& rmHistory) {
    int choice = -1;
    system("cls");
    while (choice != 0) {
        system("cls");
        cout << "\n-----------------------------";
        cout <<CYAN << "\n=== Banking Mode ===" << RESET;
           cout << "\n-----------------------------\n"
          <<CYAN  << "1. View Balance\n"
            << "2. Transfer Funds\n"
            << "3. Mini Statement\n"
            << "4. Account Details\n"
            << "5. Change Password\n"
            << "6. Manage Login Settings\n"
            << "7. Manage Email Alerts\n"
            << "8. Update Personal Information\n"
            << "9. Beneficiary Management\n"
            << "10. ATM Activation/Deactivation Request\n"
            << "0. Back\n" << RESET;
          cout  << "Enter choice: ";
        cin >> choice;
        if (!cin) { cin.clear(); cin.ignore(10000, '\n'); continue; }

        if (choice == 1) {
            // View Balance: Prompt for account number and display the balance
            int accNo;
            cout << "Enter account number to view balance: ";
            cin >> accNo;

            bool found = false;
            // Search for the account by number
            for (const auto& acc : bank.getAccounts()) {
                if (acc.getAccountNumber() == accNo) {
                    cout << "Account Balance for " << acc.getName() << " (Account No: " << acc.getAccountNumber() << "): "
                        << acc.getBalance() << "\n";
                    found = true;
                    break;
                }
            }

            if (!found) {
                cout << "Account not found.\n";
            }

            system("pause");
        }
        else if (choice == 2) {
            int targetAcc; double amt;
            cout << "Target Account No: "; cin >> targetAcc;
            cout << "Amount: "; cin >> amt;
            int idx = Search::linearSearchByAcc(bank.getAccounts(), targetAcc);
            if (idx == -1) {
                cout << "Target account not found.\n";
            }
            else if (account.transferTo(bank.getAccounts()[idx], amt)) {
                cout << "Transfer successful.\n";
                fm.save(bank);
                Account* receiver = &bank.getAccounts()[idx];
                bool isBenef = false;
                for (int b : account.getBeneficiaries()) {
                    if (b == receiver->getAccountNumber()) { isBenef = true; break; }
                }
                string note = isBenef ? "Beneficiary Transfer" : "Transfer";
                printReceiptPage("TRANSFER SUCCESS", &account, receiver, amt, note);
            }
            else {
                cout << "Transfer failed.\n";
            }
            system("pause");
        }

        else if (choice == 3) {
            account.printMiniStatement();
            system("pause");
        }
        else if (choice == 4) {
            cout << "Account No: " << account.getAccountNumber() << "\n";
            cout << "Name: " << account.getName() << "\n";
            cout << "Username: " << account.getUsername() << "\n";
            cout << "Type: " << accountTypeToString(account.getAccountType()) << "\n";
            // Add more details as needed
            system("pause");
        }
        else if (choice == 5) { // Change Password
            string oldpw, newpw;
            cout << "Old Password: "; cin >> oldpw;
            cout << "New Password: "; cin >> newpw;
            if (account.changePassword(oldpw, newpw)) {
                cout << "Password changed.\n";
            }
            else {
                cout << "Incorrect old password.\n";
            }
            fm.save(bank);
            system("pause");
        }
        else if (choice == 6) { // Manage Login Settings
            cout << "=== Manage Login Settings ===\n";
            cout << "1. Change Username\n";
            cout << "2. Change Password\n";
           // cout << "3. Enable/Disable Two-Factor Authentication (2FA)\n";
            cout << "Select option: ";
            int loginChoice;
            cin >> loginChoice;

            if (loginChoice == 1) {
                // Change Username
                string newUsername;
                cout << "Enter new username: ";
                cin >> newUsername;
                if (account.changeUsername(newUsername)) {
                    cout << "Username changed to " << newUsername << "\n";
                    // Update the account data in the file if needed
                }
                else {
                    cout << "Invalid username. Please try again.\n";
                }
                fm.save(bank);
                system("pause");
            }
            else if (loginChoice == 2) { // Change Password
                string oldpw, newpw;
                cout << "Old Password: "; cin >> oldpw;
                cout << "New Password: "; cin >> newpw;
                if (account.changePassword(oldpw, newpw)) {
                    cout << "Password changed.\n";
                }
                else {
                    cout << "Incorrect old password.\n";
                }
                fm.save(bank);
                system("pause");
            }
           /* else if (loginChoice == 3) {
                // Enable/Disable Two-Factor Authentication
                bool enable2FA;
                cout << "Enable Two-Factor Authentication? (1 for Yes, 0 for No): ";
                cin >> enable2FA;
                account.setTwoFactorEnabled(enable2FA);
                cout << "Two-Factor Authentication " << (enable2FA ? "enabled" : "disabled") << ".\n";
                fm.save(bank);
                system("pause");
            }*/
        }
        else if (choice == 7) { // Manage Email Alerts
            int emailChoice = -1;
            while (emailChoice != 0) {
                system("cls");
                cout << "=== Manage Email Alerts ===\n";
                cout << "Current Email: " << account.getEmail() << "\n";
                cout << "Email Alerts: " << (account.isEmailAlertsEnabled() ? "Enabled" : "Disabled") << "\n";
                cout << "1. Change Email Address\n";
                cout << "2. Enable Email Alerts\n";
                cout << "3. Disable Email Alerts\n";
                cout << "0. Back\n";
                cout << "Choice: ";
                cin >> emailChoice;

                if (emailChoice == 1) {
                    string newEmail;
                    cout << "Enter new email address: "; cin >> newEmail;
                    account.setEmail(newEmail);
                    fm.save(bank);
                    cout << "Email address updated.\n";
                    system("pause");
                }
                else if (emailChoice == 2) {
                    account.setEmailAlertsEnabled(true);
                    fm.save(bank);
                    cout << "Email alerts enabled.\n";
                    system("pause");
                }
                else if (emailChoice == 3) {
                    account.setEmailAlertsEnabled(false);
                    fm.save(bank);
                    cout << "Email alerts disabled.\n";
                    system("pause");
                }
            }

        }

        // 2) REPLACE Banking Mode (choice == 8) block with this full submenu

        else if (choice == 8) { // Update Personal Information (expanded)
            int infoChoice = -1;
            while (infoChoice != 0) {
                system("cls");
                cout << "=== Update Personal Information ===\n";
                cout << "1. Change Name\n";
                cout << "2. Change Email\n";
                cout << "3. Change Username\n";
                cout << "4. Change PIN\n";
                cout << "0. Back\n";
                cout << "Choice: ";
                cin >> infoChoice;
                if (!cin) { cin.clear(); cin.ignore(10000, '\n'); continue; }

                if (infoChoice == 1) {
                    string newName;
                    cout << "Enter new name: ";
                    cin >> newName;
                    account.changeName(newName);
                    fm.save(bank);
                    cout << "Name updated.\n";
                    system("pause");
                }
                else if (infoChoice == 2) {
                    string newEmail;
                    cout << "Enter new email: ";
                    cin >> newEmail;
                    account.setEmail(newEmail);
                    fm.save(bank);
                    cout << "Email updated.\n";
                    system("pause");
                }
                else if (infoChoice == 3) {
                    string newUser;
                    cout << "Enter new username: ";
                    cin >> newUser;

                    // OPTIONAL: prevent duplicates in the bank
                    bool taken = false;
                    for (const auto& a : bank.getAccounts()) {
                        if (a.getUsername() == newUser && a.getAccountNumber() != account.getAccountNumber()) {
                            taken = true; break;
                        }
                    }
                    if (taken) {
                        cout << "Username already taken.\n";
                    }
                    else if (account.changeUsername(newUser)) {
                        fm.save(bank);
                        cout << "Username updated.\n";
                    }
                    else {
                        cout << "Invalid username.\n";
                    }
                    system("pause");
                }
                else if (infoChoice == 4) {
                    int oldPin, newPin;
                    cout << "Enter old PIN: ";
                    cin >> oldPin;
                    cout << "Enter new PIN: ";
                    cin >> newPin;

                    if (account.changePin(oldPin, newPin)) {
                        fm.save(bank);
                        cout << "PIN updated.\n";
                    }
                    else {
                        cout << "PIN change failed (wrong old PIN).\n";
                    }
                    system("pause");
                }
            }
        }

        else if (choice == 9) { // Beneficiary Management
            int bchoice = -1;
            while (bchoice != 0) {
                system("cls");
                cout << "=== Beneficiary Management ===\n"
                    << "1. Add Beneficiary\n"
                    << "2. Remove Beneficiary\n"
                    << "3. List Beneficiaries\n"
                    << "0. Back\n"
                    << "Choice: ";
                cin >> bchoice;
                if (bchoice == 1) {
                    int bacc;
                    cout << "Enter beneficiary account number: "; cin >> bacc;
                    account.addBeneficiary(bacc);
                    cout << "Beneficiary added.\n";
                    system("pause");
                }
                else if (bchoice == 2) {
                    int bacc;
                    cout << "Enter beneficiary account number to remove: "; cin >> bacc;
                    account.removeBeneficiary(bacc);
                    cout << "Beneficiary removed.\n";
                    system("pause");
                }
                else if (bchoice == 3) {
                    cout << "Beneficiaries:\n";
                    for (int b : account.getBeneficiaries()) cout << " - " << b << "\n";
                    system("pause");
                }
                fm.save(bank);
            }
        }

        else if (choice == 10) {
            system("cls");
            cout << "=== ATM Request ===\n";
            cout << "ATM Status: " << (account.isAtmActive() ? "ACTIVE" : "LOCKED") << "\n";

            if (bank.hasPendingAtmRequest(account.getAccountNumber())) {
                cout << "You already have a pending request. Please wait for admin approval.\n";
                system("pause");
            }
            else {
                cout << "1. Request Deactivate ATM\n";
                cout << "2. Request Activate ATM\n";
                cout << "0. Back\n";
                cout << "Choice: ";
                int rch; cin >> rch;

                bool ok = false;
                if (rch == 1) ok = bank.submitAtmRequest(account.getAccountNumber(), "LOCK");
                else if (rch == 2) ok = bank.submitAtmRequest(account.getAccountNumber(), "UNLOCK");

                if (rch == 0) { /* back */ }
                else if (ok) cout << "Request submitted successfully. Admin will review it.\n";
                else cout << "Request failed (maybe a request is already pending).\n";

                rmPending.save(bank.getAtmRequests());

                // IMPORTANT: save requests (we will do it in main using RequestManager)
                system("pause");
            }
        }

    }
}

static void showLoginNotifications(int accNo, Bank& bank, RequestManager& historyRM) {
    bool any = false;
    auto& hist = bank.getAtmRequestHistory();

    for (auto& r : hist) {
        if (r.accountNo == accNo && r.processed && !r.notified) {
            any = true;
            cout << "\n🔔 Notification: Your ATM request (" << r.action << ") was "
                << (r.approved ? "APPROVED" : "REJECTED")
                << " on " << r.date << " at " << r.time << ".\n";
            r.notified = true;
        }
    }

    if (any) {
        historyRM.save(bank.getAtmRequestHistory());
        cout << "\n";
        system("pause");
    }
}

int main() {
    Bank bank;
    FileManager fm("accounts.dat");
    fm.load(bank);
    RequestManager rmPending("atm_requests.dat");
    rmPending.load(bank.getAtmRequests());

    RequestManager rmHistory("atm_requests_history.dat");
    rmHistory.load(bank.getAtmRequestHistory());

    bool isAdmin = false;  // Flag to track if user is admin
    int loggedInIdx = -1;

    // Create a dummy account for ATM initialization if needed
    Account dummyAccount;  // Create a dummy account to pass to ATM (you may want to select a specific account)

    ATM atm(bank, dummyAccount); // Now passing valid Bank and Account objects

    while (true) {
        cout << "\n--------------------------------------------";
        cout << CYAN << "\n==== Welcome to Mobile Banking ====" << RESET;
            cout << "\n--------------------------------------------\n"
           <<CYAN << "1. Login\n"
            << "2. Register\n"
            << "0. Exit\n" << RESET;
           cout << "Choice: ";
        int firstChoice;
        cin >> firstChoice;

        if (firstChoice == 0) return 0;

        if (firstChoice == 2) {
            int acc;
            string name, user, pw, email;
            double dep;
            int pin;
            AccountType type = askAccountType();
            
            cout << "Choose Username: "; cin >> user;
            cout << "Choose Password: "; cin >> pw;
            cout << "Account No: "; cin >> acc;
            cout << "Details for ATM"<<endl;
            cout << "Name: "; cin >> name;
            cout << "Initial Deposit: "; cin >> dep;
            cout << "PIN: "; cin >> pin;
            cout << "Email Address: "; cin >> email;

            if (bank.createAccount(acc, name, dep, pin, user, pw, type)) {
                bank.getAccounts().back().setEmail(email);
                cout << "Registration successful.\n";
                fm.save(bank);
            }
            else {
                cout << "Registration failed (duplicate username/account OR student limits).\n";
            }
        }

        else if (firstChoice == 1) {
            string user, pw;
            cout << "Username: "; cin >> user;
            cout << "Password: "; cin >> pw;

            // Special case for admin login
            if (user == "admin" && pw == "admin123") {
                isAdmin = true;
                loggedInIdx = -1; // Not needed for admin
                cout << "Welcome Admin!\n";
                break; // Proceed to admin menu
            }

            int idx = bank.authenticateUser(user, pw);
            if (idx != -1) {
                cout << "Login successful.\n";
                int accNo = bank.getAccounts()[idx].getAccountNumber();
                showLoginNotifications(accNo, bank, rmHistory);
                loggedInIdx = idx;
                break; // Proceed to mode selection
            }
            else {
                cout << "Login failed.\n";
            }
        }
    }

    // Admin Login Flow
    if (isAdmin) {
        adminMenu(bank, fm, rmPending, rmHistory);  // Always show admin menu if admin
    }
    else if (loggedInIdx != -1) {
        int modeChoice = -1;
        while (modeChoice != 0) {
            system("cls");
            cout << "\n-----------------------------";
            cout << CYAN << "\nSelect Mode:"<<RESET;
                cout << "\n-----------------------------\n"
               <<CYAN << "1. ATM Mode\n"
                << "2. Banking Mode\n"
               << "0. Logout\n" << RESET;
                cout<< "Choice: ";
            cin >> modeChoice;

            if (!cin) { cin.clear(); cin.ignore(10000, '\n'); continue; }

            if (modeChoice == 1) {
                atmMenu(atm);  // Pass the `atm` object here correctly
            }
            else if (modeChoice == 2) {
                bankingMenu(bank, bank.getAccounts()[loggedInIdx], fm, rmPending, rmHistory);
            }
        }
    }

    fm.save(bank);
    rmPending.save(bank.getAtmRequests());
    rmHistory.save(bank.getAtmRequestHistory());
    cout << "Goodbye!\n";
    return 0;
}