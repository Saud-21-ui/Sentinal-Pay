// SentinelPay - Fraud Alert System for bank withdrawals
// OOP + DSA Project, Fall 2026
//
// What it does:
// reads accounts and transactions from files, checks every withdrawal
// against 3 fraud rules, and if the risk is high it holds the money and
// makes an alert. An analyst can then block or approve the alert.

#include <iostream>
#include <fstream>
#include <sstream>
#include <string>
#include <vector>
#include <stdexcept>
#include <iomanip>
#include <cstdlib>

using namespace std;


// ---------------- Exceptions ----------------
// both come from runtime_error so one catch block can handle them

class InsufficientFundsException : public runtime_error
{
public:
    InsufficientFundsException(string msg) : runtime_error(msg) {}
};

class InvalidDataException : public runtime_error
{
public:
    InvalidDataException(string msg) : runtime_error(msg) {}
};


// ---------------- Transaction ----------------

class Transaction
{
private:
    string id;
    int accNo;
    string type;     // DEPOSIT or WITHDRAW
    double amount;
    string city;
    string time;     // like 09:30
    int minutes;     // time in minutes from 00:00, easier to subtract

public:
    Transaction()
    {
        accNo = 0;
        amount = 0;
        minutes = 0;
    }

    Transaction(string i, int a, string ty, double amt, string c, string tm)
    {
        // check the data first, if anything is wrong we throw
        if (ty != "DEPOSIT" && ty != "WITHDRAW")
            throw InvalidDataException("wrong transaction type " + ty);
        if (amt <= 0)
            throw InvalidDataException("amount must be more than 0");
        if (tm.length() != 5 || tm[2] != ':')
            throw InvalidDataException("time should be HH:MM");

        int h = atoi(tm.substr(0, 2).c_str());
        int m = atoi(tm.substr(3, 2).c_str());
        if (h < 0 || h > 23 || m < 0 || m > 59)
            throw InvalidDataException("time is not valid " + tm);

        id = i;
        accNo = a;
        type = ty;
        amount = amt;
        city = c;
        time = tm;
        minutes = h * 60 + m;
    }

    string getId()      { return id; }
    int getAccNo()      { return accNo; }
    double getAmount()  { return amount; }
    string getCity()    { return city; }
    int getMinutes()    { return minutes; }
    bool isWithdraw()   { return type == "WITHDRAW"; }

    // operator overloading so we can just do cout << t
    friend ostream& operator<<(ostream& out, const Transaction& t)
    {
        out << t.id << " | Acc " << t.accNo << " | " << t.type << " | PKR "
            << t.amount << " | " << t.city << " | " << t.time;
        return out;
    }
};


// ---------------- Linked List ----------------
// keeps the approved withdrawals of one account (used for the average)

struct Node
{
    Transaction data;
    Node* next;
};

class TransactionList
{
private:
    Node* head;
    Node* tail;
    int count;

public:
    TransactionList()
    {
        head = NULL;
        tail = NULL;
        count = 0;
    }

    ~TransactionList()
    {
        while (head != NULL)
        {
            Node* temp = head;
            head = head->next;
            delete temp;
        }
    }

    // add at the end
    void add(Transaction t)
    {
        Node* n = new Node;
        n->data = t;
        n->next = NULL;

        if (head == NULL)
            head = n;
        else
            tail->next = n;
        tail = n;
        count++;
    }

    double average()
    {
        if (count == 0)
            return 0;

        double sum = 0;
        Node* temp = head;
        while (temp != NULL)
        {
            sum += temp->data.getAmount();
            temp = temp->next;
        }
        return sum / count;
    }

    int size() { return count; }

    void print()
    {
        if (head == NULL)
            cout << "  no withdrawals yet" << endl;

        Node* temp = head;
        while (temp != NULL)
        {
            cout << "  " << temp->data << endl;
            temp = temp->next;
        }
    }
};


// ---------------- Queue ----------------
// FIFO queue that only keeps withdrawals from the last 10 minutes.
// new ones go in the back, old ones come out of the front

class TransactionQueue
{
private:
    Node* front;
    Node* rear;
    int count;

public:
    TransactionQueue()
    {
        front = NULL;
        rear = NULL;
        count = 0;
    }

    ~TransactionQueue()
    {
        while (count > 0)
            dequeue();
    }

    void enqueue(Transaction t)
    {
        Node* n = new Node;
        n->data = t;
        n->next = NULL;

        if (rear == NULL)
            front = n;
        else
            rear->next = n;
        rear = n;
        count++;
    }

    void dequeue()
    {
        if (front == NULL)
            return;

        Node* temp = front;
        front = front->next;
        if (front == NULL)
            rear = NULL;
        delete temp;
        count--;
    }

    Transaction peek() { return front->data; }
    int size()         { return count; }
};


// ---------------- Stack ----------------
// LIFO stack of alert numbers, used for the undo option

struct StackNode
{
    int value;
    StackNode* next;
};

class Stack
{
private:
    StackNode* top;

public:
    Stack() { top = NULL; }

    ~Stack()
    {
        while (!isEmpty())
            pop();
    }

    void push(int v)
    {
        StackNode* n = new StackNode;
        n->value = v;
        n->next = top;
        top = n;
    }

    int pop()
    {
        if (isEmpty())
            throw runtime_error("nothing to undo");

        StackNode* temp = top;
        int v = temp->value;
        top = top->next;
        delete temp;
        return v;
    }

    bool isEmpty() { return top == NULL; }
};


// ---------------- Accounts ----------------
// Account is abstract (has pure virtual functions) so we can only make
// a SavingsAccount or a CurrentAccount

class Account
{
private:
    int number;
    string owner;
    double balance;     // private, only deposit and withdraw can change it

public:
    TransactionList history;   // approved withdrawals
    TransactionQueue recent;   // withdrawals in last 10 min
    string lastCity;
    int lastMinutes;

    Account(int n, string o, double b)
    {
        number = n;
        owner = o;
        balance = b;
        lastCity = "";
        lastMinutes = 0;
    }

    virtual ~Account() {}

    int getNumber()     { return number; }
    double getBalance() { return balance; }

    void deposit(double amt)
    {
        balance += amt;
    }

    void withdraw(double amt)
    {
        // getLimit() is virtual so savings and current give different limits
        if (amt > getLimit())
            throw InvalidDataException(getType() + " limit is PKR " + to_string((int)getLimit()));
        if (amt > balance)
            throw InsufficientFundsException("not enough balance in " + to_string(number));

        balance -= amt;
    }

    virtual double getLimit() = 0;
    virtual string getType() = 0;

    void print()
    {
        cout << "Acc " << number << " | " << getType() << " | " << owner
             << " | Balance PKR " << balance;
    }
};

class SavingsAccount : public Account
{
public:
    SavingsAccount(int n, string o, double b) : Account(n, o, b) {}
    double getLimit() { return 50000; }
    string getType()  { return "Savings"; }
};

class CurrentAccount : public Account
{
public:
    CurrentAccount(int n, string o, double b) : Account(n, o, b) {}
    double getLimit() { return 500000; }
    string getType()  { return "Current"; }
};


// ---------------- BST ----------------
// accounts are stored in a binary search tree by account number.
// smaller numbers go left, bigger go right

struct TreeNode
{
    Account* acc;
    TreeNode* left;
    TreeNode* right;
};

class AccountBST
{
private:
    TreeNode* root;

    TreeNode* insert(TreeNode* node, Account* a)
    {
        if (node == NULL)
        {
            TreeNode* n = new TreeNode;
            n->acc = a;
            n->left = NULL;
            n->right = NULL;
            return n;
        }

        if (a->getNumber() < node->acc->getNumber())
            node->left = insert(node->left, a);
        else
            node->right = insert(node->right, a);
        return node;
    }

    // inorder = left, root, right. this gives sorted order
    void inorder(TreeNode* node, vector<Account*>& list)
    {
        if (node == NULL)
            return;
        inorder(node->left, list);
        list.push_back(node->acc);
        inorder(node->right, list);
    }

    void destroy(TreeNode* node)
    {
        if (node == NULL)
            return;
        destroy(node->left);
        destroy(node->right);
        delete node->acc;
        delete node;
    }

public:
    AccountBST()  { root = NULL; }
    ~AccountBST() { destroy(root); }

    void insert(Account* a)
    {
        root = insert(root, a);
    }

    Account* search(int num)
    {
        TreeNode* temp = root;
        while (temp != NULL)
        {
            if (num == temp->acc->getNumber())
                return temp->acc;
            else if (num < temp->acc->getNumber())
                temp = temp->left;
            else
                temp = temp->right;
        }
        return NULL;
    }

    void getSorted(vector<Account*>& list)
    {
        inorder(root, list);
    }
};


// ---------------- Fraud Rules ----------------
// FraudRule is the base class. every rule has its own check() function.
// the bank keeps base class pointers so it calls the right check() at runtime

class FraudRule
{
protected:
    string name;
    int points;

public:
    FraudRule(string n, int p)
    {
        name = n;
        points = p;
    }

    virtual ~FraudRule() {}
    string getName() { return name; }

    // returns the points if the rule is broken, otherwise 0
    virtual int check(Transaction t, Account* a, string& reason) = 0;
};

// rule 1: more than 3 withdrawals in 10 minutes
class VelocityRule : public FraudRule
{
public:
    VelocityRule() : FraudRule("Velocity", 40) {}

    int check(Transaction t, Account* a, string& reason)
    {
        if (a->recent.size() > 3)
        {
            reason = to_string(a->recent.size()) + " withdrawals in 10 minutes";
            return points;
        }
        return 0;
    }
};

// rule 2: amount is more than 5 times the normal average
class AmountSpikeRule : public FraudRule
{
public:
    AmountSpikeRule() : FraudRule("Amount spike", 40) {}

    int check(Transaction t, Account* a, string& reason)
    {
        // need at least 3 old withdrawals to know what is normal
        if (a->history.size() < 3)
            return 0;

        double avg = a->history.average();
        if (t.getAmount() > avg * 5)
        {
            reason = "PKR " + to_string((int)t.getAmount()) + ", normal is PKR " + to_string((int)avg);
            return points;
        }
        return 0;
    }
};

// rule 3: different city within 60 minutes of the last withdrawal
class LocationRule : public FraudRule
{
public:
    LocationRule() : FraudRule("Location", 30) {}

    int check(Transaction t, Account* a, string& reason)
    {
        if (a->lastCity == "" || a->lastCity == t.getCity())
            return 0;

        int gap = t.getMinutes() - a->lastMinutes;
        if (gap < 60)
        {
            reason = a->lastCity + " to " + t.getCity() + " in " + to_string(gap) + " minutes";
            return points;
        }
        return 0;
    }
};


// ---------------- Alert + sorting ----------------

struct Alert
{
    int id;
    Transaction t;
    int risk;
    string reasons;
    string status;   // OPEN, BLOCKED, APPROVED or REJECTED
};

// insertion sort, highest risk first
void sortAlerts(vector<Alert>& list)
{
    for (int i = 1; i < list.size(); i++)
    {
        Alert key = list[i];
        int j = i - 1;
        while (j >= 0 && list[j].risk < key.risk)
        {
            list[j + 1] = list[j];
            j--;
        }
        list[j + 1] = key;
    }
}

// splits one csv line by commas
vector<string> split(string line)
{
    // windows files can have \r at the end
    if (line.length() > 0 && line[line.length() - 1] == '\r')
        line.erase(line.length() - 1);

    vector<string> parts;
    string word;
    stringstream ss(line);
    while (getline(ss, word, ','))
        parts.push_back(word);
    return parts;
}

// string to number, throws our own exception if it is not a number
double toNumber(string s)
{
    try
    {
        return stod(s);
    }
    catch (...)
    {
        throw InvalidDataException(s + " is not a number");
    }
}


// ---------------- Bank ----------------
// this class connects everything together

class Bank
{
private:
    AccountBST accounts;
    FraudRule* rules[3];
    vector<Alert> alerts;
    Stack decisions;
    int approved;
    int rejected;

public:
    Bank()
    {
        approved = 0;
        rejected = 0;
        rules[0] = new VelocityRule();
        rules[1] = new AmountSpikeRule();
        rules[2] = new LocationRule();
    }

    ~Bank()
    {
        for (int i = 0; i < 3; i++)
            delete rules[i];
    }

    void loadAccounts(string fileName)
    {
        ifstream file(fileName);
        if (!file)
            throw InvalidDataException("could not open " + fileName);

        string line;
        int count = 0;
        while (getline(file, line))
        {
            if (line == "" || line[0] == '#')   // skip empty lines and comments
                continue;

            vector<string> f = split(line);
            if (f.size() != 4)
                continue;

            int num = (int)toNumber(f[0]);
            double bal = toNumber(f[3]);

            if (f[2] == "SAVINGS")
                accounts.insert(new SavingsAccount(num, f[1], bal));
            else
                accounts.insert(new CurrentAccount(num, f[1], bal));
            count++;
        }
        cout << "Loaded " << count << " accounts" << endl;
    }

    void processFile(string fileName)
    {
        ifstream file(fileName);
        if (!file)
            throw InvalidDataException("could not open " + fileName);

        cout << "\nReading " << fileName << endl;
        string line;
        while (getline(file, line))
        {
            if (line == "" || line[0] == '#')
                continue;

            // if one line is bad we print it and move to the next line
            try
            {
                vector<string> f = split(line);
                if (f.size() != 6)
                    throw InvalidDataException("need 6 values, got " + to_string(f.size()));

                Transaction t(f[0], (int)toNumber(f[1]), f[2], toNumber(f[3]), f[4], f[5]);
                processTransaction(t);
            }
            catch (runtime_error& e)
            {
                cout << "  [BAD LINE] " << line << " -> " << e.what() << endl;
            }
        }

        cout << "Approved: " << approved << " | Alerts: " << alerts.size()
             << " | Rejected: " << rejected << endl;
    }

    void processTransaction(Transaction t)
    {
        Account* acc = accounts.search(t.getAccNo());
        if (acc == NULL)
            throw InvalidDataException("account " + to_string(t.getAccNo()) + " not found");

        // deposits are never fraud here, just add the money
        if (!t.isWithdraw())
        {
            acc->deposit(t.getAmount());
            approved++;
            return;
        }

        // 1. add to the queue and remove anything older than 10 minutes
        acc->recent.enqueue(t);
        while (acc->recent.peek().getMinutes() < t.getMinutes() - 10)
            acc->recent.dequeue();

        // 2. run all 3 rules and add up the points
        Alert a;
        a.risk = 0;
        for (int i = 0; i < 3; i++)
        {
            string reason;
            int p = rules[i]->check(t, acc, reason);
            if (p > 0)
            {
                a.risk += p;
                a.reasons += "   - " + rules[i]->getName() + ": " + reason + "\n";
            }
        }

        // 3. remember city and time for the location rule next time
        acc->lastCity = t.getCity();
        acc->lastMinutes = t.getMinutes();

        // 4. risk 40 or more means we hold it and make an alert
        if (a.risk >= 40)
        {
            a.id = alerts.size() + 1;
            a.t = t;
            a.status = "OPEN";
            alerts.push_back(a);
            cout << "  [ALERT]    " << t << " | Risk " << a.risk << endl;
            return;
        }

        // 5. looks safe so do the withdrawal
        try
        {
            acc->withdraw(t.getAmount());
            acc->history.add(t);
            approved++;
        }
        catch (runtime_error& e)
        {
            rejected++;
            cout << "  [REJECTED] " << t << " | " << e.what() << endl;
        }
    }

    void showAlerts()
    {
        if (alerts.size() == 0)
        {
            cout << "No alerts" << endl;
            return;
        }

        vector<Alert> sorted = alerts;   // copy so the original order stays
        sortAlerts(sorted);
        for (int i = 0; i < sorted.size(); i++)
            cout << "  Alert #" << sorted[i].id << " | Risk " << sorted[i].risk
                 << " | " << sorted[i].status << " | " << sorted[i].t << endl;
    }

    void handleNextAlert()
    {
        // linear search for the open alert with the highest risk
        int best = -1;
        for (int i = 0; i < alerts.size(); i++)
        {
            if (alerts[i].status == "OPEN")
            {
                if (best == -1 || alerts[i].risk > alerts[best].risk)
                    best = i;
            }
        }

        if (best == -1)
        {
            cout << "No open alerts" << endl;
            return;
        }

        Alert& a = alerts[best];
        cout << "\nAlert #" << a.id << " | Risk " << a.risk << endl;
        cout << "  " << a.t << endl << a.reasons;
        cout << "1. Block  2. Approve  3. Skip\nChoice: ";
        int c = 3;
        cin >> c;

        if (c == 1)
        {
            a.status = "BLOCKED";
            cout << "Blocked, money stays in the account" << endl;
        }
        else if (c == 2)
        {
            Account* acc = accounts.search(a.t.getAccNo());
            try
            {
                acc->withdraw(a.t.getAmount());
                a.status = "APPROVED";
                cout << "Approved, withdrawal done" << endl;
            }
            catch (runtime_error& e)
            {
                a.status = "REJECTED";
                cout << "Could not withdraw: " << e.what() << endl;
            }
        }
        else
        {
            return;   // skip, nothing to save for undo
        }

        decisions.push(best);
    }

    void undo()
    {
        int index = decisions.pop();
        Alert& a = alerts[index];

        // if we approved it, the money already left so put it back
        if (a.status == "APPROVED")
            accounts.search(a.t.getAccNo())->deposit(a.t.getAmount());

        a.status = "OPEN";
        cout << "Undo done, alert #" << a.id << " is open again" << endl;
    }

    void searchAccount(int num)
    {
        Account* acc = accounts.search(num);
        if (acc == NULL)
        {
            cout << "Account " << num << " not found" << endl;
            return;
        }

        acc->print();
        cout << " | Limit PKR " << acc->getLimit() << endl;
        cout << "Withdrawals (average PKR " << acc->history.average() << "):" << endl;
        acc->history.print();
    }

    void showAccounts()
    {
        vector<Account*> list;
        accounts.getSorted(list);
        for (int i = 0; i < list.size(); i++)
        {
            cout << "  ";
            list[i]->print();
            cout << endl;
        }
    }

    void writeReport(string fileName)
    {
        ofstream out(fileName);
        if (!out)
            throw InvalidDataException("could not create " + fileName);

        // money saved = total of all blocked alerts
        double saved = 0;
        for (int i = 0; i < alerts.size(); i++)
            if (alerts[i].status == "BLOCKED")
                saved += alerts[i].t.getAmount();

        vector<Alert> sorted = alerts;
        sortAlerts(sorted);

        out << fixed << setprecision(2);
        out << "SentinelPay Fraud Report" << endl;
        out << "------------------------" << endl;
        out << "Approved: " << approved << endl;
        out << "Rejected: " << rejected << endl;
        out << "Alerts:   " << alerts.size() << endl;
        out << "Money saved by blocking: PKR " << saved << endl << endl;

        out << "Alerts (highest risk first):" << endl;
        for (int i = 0; i < sorted.size(); i++)
            out << "Alert #" << sorted[i].id << " | Risk " << sorted[i].risk << " | "
                << sorted[i].status << " | " << sorted[i].t << endl << sorted[i].reasons;

        out << endl << "Accounts:" << endl;
        vector<Account*> list;
        accounts.getSorted(list);
        for (int i = 0; i < list.size(); i++)
            out << "  Acc " << list[i]->getNumber() << " | " << list[i]->getType()
                << " | Balance PKR " << list[i]->getBalance() << endl;

        cout << "Report saved in " << fileName << endl;
    }
};


// ---------------- Tests ----------------

int passed = 0, failed = 0;

void test(bool ok, string name)
{
    if (ok)
    {
        cout << "  [PASS] " << name << endl;
        passed++;
    }
    else
    {
        cout << "  [FAIL] " << name << endl;
        failed++;
    }
}

void runTests()
{
    passed = 0;
    failed = 0;
    cout << "\nRunning tests..." << endl;

    // 1. queue
    TransactionQueue q;
    q.enqueue(Transaction("A", 1, "WITHDRAW", 100, "Lahore", "10:00"));
    q.enqueue(Transaction("B", 1, "WITHDRAW", 200, "Lahore", "10:01"));
    q.dequeue();
    test(q.peek().getId() == "B" && q.size() == 1, "queue removes the oldest first");

    // 2. stack
    Stack s;
    s.push(1);
    s.push(2);
    test(s.pop() == 2 && s.pop() == 1, "stack removes the newest first");

    // 3. linked list
    TransactionList list;
    list.add(Transaction("A", 1, "WITHDRAW", 1000, "Lahore", "09:00"));
    list.add(Transaction("B", 1, "WITHDRAW", 3000, "Lahore", "09:30"));
    test(list.size() == 2 && list.average() == 2000, "linked list average is right");

    // 4 and 5. bst
    AccountBST tree;
    tree.insert(new SavingsAccount(50, "X", 1000));
    tree.insert(new SavingsAccount(30, "Y", 1000));
    tree.insert(new SavingsAccount(70, "Z", 1000));
    test(tree.search(30) != NULL && tree.search(99) == NULL, "bst search works");
    vector<Account*> v;
    tree.getSorted(v);
    test(v[0]->getNumber() == 30 && v[2]->getNumber() == 70, "bst inorder is sorted");

    // 6. savings limit
    SavingsAccount sa(1, "Test", 100000);
    bool err = false;
    try { sa.withdraw(60000); }
    catch (InvalidDataException&) { err = true; }
    test(err, "savings account stops withdrawal over 50000");

    // 7. not enough money
    SavingsAccount poor(2, "Test", 500);
    err = false;
    try { poor.withdraw(1000); }
    catch (InsufficientFundsException&) { err = true; }
    test(err, "withdraw more than balance throws exception");

    // 8. spike rule
    CurrentAccount ca(3, "Test", 100000);
    for (int i = 0; i < 3; i++)
        ca.history.add(Transaction("H", 3, "WITHDRAW", 2000, "Lahore", "09:00"));
    AmountSpikeRule spike;
    string reason;
    test(spike.check(Transaction("BIG", 3, "WITHDRAW", 15000, "Lahore", "12:00"), &ca, reason) == 40,
         "spike rule catches 15000 when average is 2000");

    // 9. sorting
    vector<Alert> al(3);
    al[0].risk = 40;
    al[1].risk = 70;
    al[2].risk = 30;
    sortAlerts(al);
    test(al[0].risk == 70 && al[2].risk == 30, "alerts sorted highest risk first");

    // 10. bad amount
    err = false;
    try { Transaction bad("X", 1, "WITHDRAW", -50, "Lahore", "10:00"); }
    catch (InvalidDataException&) { err = true; }
    test(err, "negative amount throws exception");

    cout << passed << " passed, " << failed << " failed" << endl;
}


// ---------------- Main menu ----------------

int main()
{
    Bank bank;
    cout << fixed << setprecision(2);

    try
    {
        bank.loadAccounts("data/accounts.txt");
    }
    catch (runtime_error& e)
    {
        cout << "Error: " << e.what() << endl;
    }

    int choice = -1;
    while (choice != 0)
    {
        cout << "\n===== SentinelPay =====" << endl;
        cout << "1. Process transactions" << endl;
        cout << "2. Process bad test file" << endl;
        cout << "3. Show alerts" << endl;
        cout << "4. Handle next alert" << endl;
        cout << "5. Undo last decision" << endl;
        cout << "6. Search account" << endl;
        cout << "7. Show all accounts" << endl;
        cout << "8. Write report" << endl;
        cout << "9. Run tests" << endl;
        cout << "0. Exit" << endl;
        cout << "Enter choice: ";

        // if the user types letters instead of a number
        if (!(cin >> choice))
        {
            if (cin.eof())
                break;
            cin.clear();
            cin.ignore(1000, '\n');
            cout << "Please enter a number" << endl;
            choice = -1;
            continue;
        }

        try
        {
            if (choice == 1)
                bank.processFile("data/transactions.csv");
            else if (choice == 2)
                bank.processFile("data/transactions_bad.csv");
            else if (choice == 3)
                bank.showAlerts();
            else if (choice == 4)
                bank.handleNextAlert();
            else if (choice == 5)
                bank.undo();
            else if (choice == 6)
            {
                int num = 0;
                cout << "Account number: ";
                cin >> num;
                bank.searchAccount(num);
            }
            else if (choice == 7)
                bank.showAccounts();
            else if (choice == 8)
                bank.writeReport("data/report.txt");
            else if (choice == 9)
                runTests();
            else if (choice != 0)
                cout << "Wrong choice, try again" << endl;
        }
        catch (runtime_error& e)
        {
            cout << "Error: " << e.what() << endl;
        }
    }

    cout << "Bye!" << endl;
    return 0;
}
