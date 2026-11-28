#include <iostream>
#include <fstream>
#include <sstream>
#include <vector>
#include <string>
#include <algorithm>
#include <iomanip>
#include <stdexcept>
using namespace std;


class Ticket {
    public:
        int id;
        string name;
        string category;
        int minutes;
        int arrival;

        Ticket() {
            id = 0;
            minutes = 0;
            arrival = 0;
        }
        Ticket(vector<string> records)
            {
                id       = 0;
                arrival  = stoi(records[0]);
                name     = records[1];
                category = records[2];
                minutes  = stoi(records[3]);

                if (arrival < 0 || minutes <= 0 || name.empty()) throw invalid_argument("bad ticket");
            }
        string describe() const {
            return "#" + to_string(id) + " " + name + ", " + category + ", " + to_string(minutes) + " min";
        }
};

Ticket makeTicket(string name, string category, int minutes, int arrival = 0) {
    vector<string> fields = {to_string(arrival), name, category, to_string(minutes)};
    return Ticket(fields);
}

// ---------------------------------------------------------------------------
// TicketQueue: circular array, position 0 is the front
// ---------------------------------------------------------------------------
class TicketQueue {
    private:
        Ticket* data;
        int cap;
        int head;
        int count;

        int phys(int i) {
            return (head + i) % cap;
        }
        void grow() {
            Ticket* bigger = new Ticket[cap * 2];
            for (int i = 0; i < count; i++) bigger[i] = data[phys(i)];
            delete[] data;
            data = bigger;
            cap = cap * 2;
            head = 0;
        }
        void check(int pos, int limit) {
            if (pos < 0 || pos >= limit) throw out_of_range("position out of range");
        }

    public:
        TicketQueue(int startCap = 8) {
            cap = startCap;
            head = 0;
            count = 0;
            data = new Ticket[cap];
        }
        ~TicketQueue() { delete[] data; }
        TicketQueue(const TicketQueue&) = delete;
        TicketQueue& operator=(const TicketQueue&) = delete;

        bool empty() { return count == 0; }
        int size() { return count; }
        int capacity() { return cap; }
        void clear() {
            head = 0;
            count = 0;
        }
        Ticket& at(int pos) {
            check(pos, count);
            return data[phys(pos)];
        }
        void enqueue(const Ticket& t) {
            if (count == cap) grow();
            data[phys(count)] = t;
            count++;
        }
        Ticket dequeue() {
            check(0, count);
            Ticket t = data[head];
            head = (head + 1) % cap;
            count--;
            return t;
        }
        int indexOf(int id) {
            for (int i = 0; i < count; i++) {
                if (data[phys(i)].id == id) return i;
            }
            return -1;
        }
        Ticket removeAt(int pos) {
            check(pos, count);
            Ticket t = data[phys(pos)];
            for (int i = pos; i < count - 1; i++) data[phys(i)] = data[phys(i + 1)];
            count--;
            return t;
        }
        void insertAt(int pos, const Ticket& t) {
            if (pos != count) check(pos, count);
            if (count == cap) grow();
            for (int i = count; i > pos; i--) data[phys(i)] = data[phys(i - 1)];
            data[phys(pos)] = t;
            count++;
        }
        int waitBefore(int pos) {
            int sum = 0;
            for (int i = 0; i < pos; i++) sum += data[phys(i)].minutes;
            return sum;
        }
        int totalMinutes() { return waitBefore(count); }
};

// ---------------------------------------------------------------------------
// ActionStack: dynamic array, last action on top
// ---------------------------------------------------------------------------
class Action {
    public:
        char type;          // A = add, S = serve, C = cancel
        Ticket ticket;
        int pos;            // old position (cancel)
};

class ActionStack {
    private:
        Action* data;
        int cap;
        int top;

    public:
        ActionStack(int startCap = 8) {
            cap = startCap;
            top = 0;
            data = new Action[cap];
        }
        ~ActionStack() { delete[] data; }
        ActionStack(const ActionStack&) = delete;
        ActionStack& operator=(const ActionStack&) = delete;

        bool empty() { return top == 0; }
        int size() { return top; }
        void clear() { top = 0; }
        void push(const Action& a) {
            if (top == cap) {
                Action* bigger = new Action[cap * 2];
                for (int i = 0; i < top; i++) bigger[i] = data[i];
                delete[] data;
                data = bigger;
                cap = cap * 2;
            }
            data[top] = a;
            top++;
        }
        Action pop() {
            if (top == 0) throw out_of_range("pop from an empty stack");
            top--;
            return data[top];
        }
};

string lower(string s) {
    for (int i = 0; i < (int)s.size(); i++) s[i] = tolower((unsigned char)s[i]);
    return s;
}

class HelpDesk {
    private:
        TicketQueue queue;
        ActionStack undoStack;
        vector<Ticket> served;
        int nextId;
        int skippedLines;
        int loadedCount;

        void show(int pos) {
            Ticket& t = queue.at(pos);
            cout << "Ticket #" << t.id << " (" << t.name << ", " << t.category << ") is at position "
                 << pos + 1 << " of " << queue.size() << ", estimated wait "
                 << queue.waitBefore(pos) << " min" << endl;
        }

    public:
        HelpDesk() {
            nextId = 1;
            skippedLines = 0;
            loadedCount = 0;
        }
        int size() { return queue.size(); }
        int servedCount() { return served.size(); }
        int skipped() { return skippedLines; }
        int loaded() { return loadedCount; }
        int nextTicketId() { return nextId; }
        bool canUndo() { return !undoStack.empty(); }
        string idList() {
            string s = "";
            for (int i = 0; i < queue.size(); i++) s += (i > 0 ? "," : "") + to_string(queue.at(i).id);
            return s;
        }

        // ---------- 1: files (CSV: arrival_minute,student_name,category,minutes_needed) ----------
        vector<string> parseCSVLine(const string& line) {
            vector<string> cells;
            string currentCell = "";
            bool insideQuotes = false;

            for (size_t i = 0; i < line.length(); ++i) {
                char ch = line[i];

                if (ch == '"') {
                    if (insideQuotes && i + 1 < line.length() && line[i + 1] == '"') {
                        currentCell += '"';
                        i++;
                    } else {
                        insideQuotes = !insideQuotes;
                    }
                }
                else if (ch == ',' && !insideQuotes) {
                    cells.push_back(currentCell);
                    currentCell = "";
                }
                else if (ch != '\r') {
                    currentCell += ch;
                }
            }

            cells.push_back(currentCell);
            return cells;
        }
        bool readDay(string fileName, vector<Ticket>& day) {
            ifstream file(fileName);
            if (!file.is_open()) {
                cerr << "Error: Could not open the file." << endl;
                return false;
            }

            day.clear();
            skippedLines = 0;

            string line;
            while (getline(file, line)) {
                if (line.empty()) continue;
                vector<string> rowCells = parseCSVLine(line);

                // the header line and any bad line fail here and are skipped
                if (rowCells.size() < 4) {
                    skippedLines++;
                    continue;
                }
                try {
                    day.push_back(Ticket(rowCells));
                } catch (...) {
                    skippedLines++;
                }
            }
            return true;
        }
        bool loadData(string fileName) {
            vector<Ticket> day;
            if (!readDay(fileName, day)) return false;

            for (int i = 0; i < (int)day.size(); i++) {
                day[i].id = nextId++;
                queue.enqueue(day[i]);
            }
            undoStack.clear();              // loaded tickets are not agent actions
            loadedCount = day.size();
            return true;
        }
        bool saveData(string fileName) {
            ofstream out(fileName);
            if (!out.is_open()) return false;
            out << "arrival_minute,student_name,category,minutes_needed" << endl;
            for (int i = 0; i < queue.size(); i++) {
                Ticket& t = queue.at(i);
                out << t.arrival << "," << t.name << "," << t.category << "," << t.minutes << endl;
            }
            return true;
        }

        // ---------- 2: add and serve ----------
        string add(string name, string category, int minutes) {
            Ticket t = makeTicket(name, category, minutes);
            t.id = nextId++;
            queue.enqueue(t);
            undoStack.push({'A', t, queue.size() - 1});
            return "Added ticket " + t.describe() + " (position " + to_string(queue.size()) + ")";
        }
        string serve() {
            if (queue.empty()) return "Nobody is waiting";
            Ticket t = queue.dequeue();
            served.push_back(t);
            undoStack.push({'S', t, 0});
            return "Serving ticket " + t.describe();
        }

        // ---------- 3: print and search ----------
        void print() {
            if (queue.empty()) {
                cout << "The queue is empty" << endl;
                return;
            }
            cout << left << setw(5) << "Pos" << setw(6) << "ID" << setw(20) << "Student"
                 << setw(14) << "Category" << "Minutes" << endl;
            for (int i = 0; i < queue.size(); i++) {
                Ticket& t = queue.at(i);
                cout << setw(5) << i + 1 << setw(6) << t.id << setw(20) << t.name
                     << setw(14) << t.category << t.minutes << endl;
            }
            cout << "Waiting: " << queue.size() << " tickets, " << queue.totalMinutes() << " minutes" << endl;
        }
        void searchId(int id) {
            int pos = queue.indexOf(id);
            if (pos < 0) cout << "Ticket #" << id << " is not in the queue" << endl;
            else show(pos);
        }
        void searchName(string text) {
            int found = 0;
            for (int i = 0; i < queue.size(); i++) {
                if (lower(queue.at(i).name).find(lower(text)) != string::npos) {
                    show(i);
                    found++;
                }
            }
            if (found == 0) cout << "No waiting ticket matches " << text << endl;
        }

        // ---------- 4: cancel ----------
        string cancel(int id) {
            int pos = queue.indexOf(id);
            if (pos < 0) return "Ticket #" + to_string(id) + " is not in the queue";
            undoStack.push({'C', queue.removeAt(pos), pos});
            return "Cancelled ticket #" + to_string(id);
        }

        // ---------- 5: undo ----------
        string undo() {
            if (undoStack.empty()) return "Nothing to undo";
            Action a = undoStack.pop();

            if (a.type == 'A') {            // last in, first out: it is still the last ticket
                queue.removeAt(queue.indexOf(a.ticket.id));
                nextId = a.ticket.id;
                return "Undid add: removed ticket " + a.ticket.describe();
            }
            if (a.type == 'S') {
                queue.insertAt(0, a.ticket);
                served.pop_back();
                return "Undid serve: ticket " + a.ticket.describe() + " is back at the front";
            }
            queue.insertAt(a.pos, a.ticket);
            return "Undid cancel: ticket " + a.ticket.describe() + " is back at position " + to_string(a.pos + 1);
        }
};

// ---------------------------------------------------------------------------
// simulation: one day, minute by minute
// ---------------------------------------------------------------------------
class SimResult {
    public:
        double average;
        int longest;
        int closing;
};

SimResult simulateDay(vector<Ticket> day, int agents) {
    stable_sort(day.begin(), day.end(),
                [](const Ticket& a, const Ticket& b) { return a.arrival < b.arrival; });

    TicketQueue line;
    vector<int> freeAt(agents, 0);
    int next = 0;
    int served = 0;
    long long totalWait = 0;
    SimResult r = {0, 0, 0};

    for (int now = 0; next < (int)day.size() || !line.empty(); now++) {
        while (next < (int)day.size() && day[next].arrival <= now) line.enqueue(day[next++]);

        for (int a = 0; a < agents && !line.empty(); a++) {
            if (freeAt[a] > now) continue;
            Ticket t = line.dequeue();
            int wait = now - t.arrival;
            totalWait += wait;
            if (wait > r.longest) r.longest = wait;
            freeAt[a] = now + t.minutes;
            if (freeAt[a] > r.closing) r.closing = freeAt[a];
            served++;
        }
    }
    if (served > 0) r.average = (double)totalWait / served;
    return r;
}

void runSimulation(HelpDesk& desk, string fileName) {
    vector<Ticket> day;
    if (!desk.readDay(fileName, day)) return;
    if (day.empty()) {
        cout << "No tickets to simulate." << endl;
        return;
    }

    cout << day.size() << " tickets from " << fileName << endl;
    cout << left << setw(10) << "Agents" << right << setw(14) << "Average wait"
         << setw(14) << "Longest wait" << setw(18) << "Last ticket done" << endl;
    for (int agents = 1; agents <= 2; agents++) {
        SimResult r = simulateDay(day, agents);
        cout << left << setw(10) << agents << right << setw(11) << fixed << setprecision(1) << r.average
             << " m" << setw(11) << r.longest << " m" << setw(16) << r.closing << " m" << endl;
    }
}

// ---------------------------------------------------------------------------
// test command (milestones 1 - 4)
// ---------------------------------------------------------------------------
int failures = 0;

void check(bool ok, string what) {
    cout << "    [" << (ok ? "PASS" : "FAIL") << "] " << what << endl;
    if (!ok) failures++;
}

Ticket numbered(int id, int minutes) {
    Ticket t = makeTicket("Student" + to_string(id), "Email", minutes);
    t.id = id;
    return t;
}

string ids(TicketQueue& q) {
    string s = "";
    for (int i = 0; i < q.size(); i++) s += (i > 0 ? "," : "") + to_string(q.at(i).id);
    return s;
}

void runTests() {
    failures = 0;

    cout << endl << "== M1: TicketQueue and ActionStack ==" << endl;
    TicketQueue q(4);
    check(q.empty() && q.size() == 0 && q.totalMinutes() == 0 && q.indexOf(1) == -1, "empty queue");
    bool threw = false;
    try { q.dequeue(); } catch (out_of_range&) { threw = true; }
    check(threw, "dequeue from an empty queue is an error");

    q.enqueue(numbered(7, 12));
    check(q.size() == 1 && q.at(0).id == 7 && q.waitBefore(0) == 0, "one element");
    check(q.dequeue().id == 7 && q.empty(), "dequeue the only element");

    for (int i = 1; i <= 4; i++) q.enqueue(numbered(i, i));
    check(q.size() == 4 && q.capacity() == 4, "full queue");
    q.dequeue();
    q.dequeue();
    q.enqueue(numbered(5, 5));
    q.enqueue(numbered(6, 6));
    check(ids(q) == "3,4,5,6" && q.capacity() == 4, "the rear wraps around the array");
    q.enqueue(numbered(7, 7));
    check(ids(q) == "3,4,5,6,7" && q.capacity() == 8, "a full queue grows and keeps its order");

    q.removeAt(0);
    q.removeAt(1);
    q.removeAt(2);
    check(ids(q) == "4,6", "removeAt at the front, middle and rear");
    q.insertAt(1, numbered(5, 5));
    q.insertAt(0, numbered(3, 3));
    q.insertAt(4, numbered(7, 7));
    check(ids(q) == "3,4,5,6,7", "insertAt at the front, middle and rear");
    check(q.waitBefore(3) == 12 && q.totalMinutes() == 25, "waiting minutes");

    ActionStack s(2);
    threw = false;
    try { s.pop(); } catch (out_of_range&) { threw = true; }
    check(s.empty() && threw, "empty stack, pop is an error");
    for (int i = 1; i <= 100; i++) s.push({'C', numbered(i, 1), i});
    bool lifo = (s.size() == 100);
    for (int i = 100; i >= 1; i--) {
        if (s.pop().ticket.id != i) lifo = false;
    }
    check(lifo && s.empty(), "100 pushes (stack grows), pops come out last in, first out");

    cout << endl << "== M2: commands ==" << endl;
    for (int victim = 1; victim <= 5; victim += 2) {
        HelpDesk d;
        for (int i = 1; i <= 5; i++) d.add("S" + to_string(i), "Email", i);
        d.cancel(victim);
        string expected = "";
        for (int i = 1; i <= 5; i++) {
            if (i != victim) expected += (expected == "" ? "" : ",") + to_string(i);
        }
        string place = (victim == 1) ? "front" : (victim == 3) ? "middle" : "rear";
        check(d.idList() == expected, "cancel at the " + place + ", order of the others unchanged");
    }
    HelpDesk d;
    d.add("Ann", "Wi-Fi", 10);
    d.add("Bob", "Printer", 20);
    d.add("Cy", "Email", 5);
    d.serve();
    check(d.idList() == "2,3" && d.servedCount() == 1, "serve takes the front ticket");
    check(d.cancel(99) == "Ticket #99 is not in the queue", "cancel of a missing id");

    cout << endl << "== M3: undo, save / load ==" << endl;
    HelpDesk u;
    check(!u.canUndo(), "nothing to undo on a new desk");
    for (int i = 1; i <= 6; i++) u.add("S" + to_string(i), "Wi-Fi", 10 + i);
    string before = u.idList();

    u.cancel(3);
    u.undo();
    check(u.idList() == before, "undo cancel: the ticket is back at its old position");
    u.serve();
    u.undo();
    check(u.idList() == before && u.servedCount() == 0, "undo serve: the ticket is back at the front");
    u.add("New", "Email", 9);
    u.undo();
    check(u.idList() == before && u.nextTicketId() == 7, "undo add: the ticket and its id are gone");

    u.serve();
    u.cancel(4);
    u.add("New", "Email", 9);
    u.undo();
    u.undo();
    u.undo();
    check(u.idList() == before, "three undos in a row restore the earlier queue exactly");

    u.saveData("tickets_test.csv");
    HelpDesk v;
    bool loaded = v.loadData("tickets_test.csv");
    check(loaded && v.loaded() == 6 && v.idList() == before, "save then load gives the same queue");
    check(!v.canUndo(), "load clears the undo history");
    remove("tickets_test.csv");

    cout << endl << "== M4: simulation ==" << endl;
    vector<Ticket> day = {makeTicket("A", "Email", 10, 0), makeTicket("B", "Email", 10, 0), makeTicket("C", "Email", 10, 5)};
    SimResult one = simulateDay(day, 1);
    SimResult two = simulateDay(day, 2);
    check(one.longest == 15 && one.closing == 30 && one.average > 8.3 && one.average < 8.4, "1 agent: waits 0, 10, 15");
    check(two.longest == 5 && two.closing == 20 && two.average > 1.6 && two.average < 1.7, "2 agents: waits 0, 0, 5");

    cout << endl << (failures == 0 ? "All checks passed." : to_string(failures) + " check(s) FAILED.") << endl;
}

string upper(string s) {
    for (int i = 0; i < (int)s.size(); i++) s[i] = toupper((unsigned char)s[i]);
    return s;
}

string strip(string s) {
    size_t a = s.find_first_not_of(" ");
    size_t b = s.find_last_not_of(" ");
    return a == string::npos ? "" : s.substr(a, b - a + 1);
}

void loadFile(HelpDesk& desk, string fileName) {
    if (!desk.loadData(fileName)) return;
    cout << "Loaded " << desk.loaded() << " tickets (" << desk.skipped()
         << " lines skipped: header or bad data), undo history cleared" << endl;
}

int main(int argc, char* argv[]) {
    HelpDesk desk;
    if (argc > 1) loadFile(desk, argv[1]);

    string line;
    while (true) {
        cout << "> " << flush;
        if (!getline(cin, line)) break;

        istringstream in(line);
        string cmd, a1;
        if (!(in >> cmd)) continue;
        cmd = upper(cmd);

        if (cmd == "QUIT") break;
        else if (cmd == "HELP") {
            cout << "add NAME | CATEGORY | MINUTES | serve | print | undo\n"
                 << "search id N | search name TEXT | cancel ID\n"
                 << "load FILE | save FILE | simulate FILE | test | quit" << endl;
        }
        else if (cmd == "ADD") {
            string rest, part;
            getline(in, rest);
            vector<string> p;
            istringstream ss(rest);
            while (getline(ss, part, '|')) p.push_back(strip(part));

            int minutes = 0;
            try { minutes = stoi(p.size() == 3 ? p[2] : "0"); } catch (...) { minutes = 0; }
            if (p.size() != 3 || p[0] == "" || minutes <= 0) cout << "Usage: add NAME | CATEGORY | MINUTES" << endl;
            else cout << desk.add(p[0], p[1], minutes) << endl;
        }
        else if (cmd == "SERVE") cout << desk.serve() << endl;
        else if (cmd == "PRINT") desk.print();
        else if (cmd == "SEARCH") {
            in >> a1;
            a1 = upper(a1);
            string rest;
            getline(in, rest);
            rest = strip(rest);
            if (a1 == "ID" && rest != "" && isdigit((unsigned char)rest[0])) desk.searchId(atoi(rest.c_str()));
            else if (a1 == "NAME" && rest != "") desk.searchName(rest);
            else cout << "Usage: search id N | search name TEXT" << endl;
        }
        else if (cmd == "CANCEL") {
            in >> a1;
            if (a1 != "" && isdigit((unsigned char)a1[0])) cout << desk.cancel(atoi(a1.c_str())) << endl;
            else cout << "Usage: cancel ID" << endl;
        }
        else if (cmd == "UNDO") cout << desk.undo() << endl;
        else if (cmd == "LOAD") {
            in >> a1;
            loadFile(desk, a1);
        }
        else if (cmd == "SAVE") {
            in >> a1;
            cout << (desk.saveData(a1) ? "Saved " + to_string(desk.size()) + " waiting tickets to " + a1 : "Could not write " + a1) << endl;
        }
        else if (cmd == "SIMULATE") {
            in >> a1;
            runSimulation(desk, a1);
        }
        else if (cmd == "TEST") runTests();
        else cout << "Unknown command. Type help." << endl;
    }
    return 0;
}
