// RailOps Railway Management & Dispatch System
// Enhanced C++17 Win32 version. The untouched uploaded source is in app_original.cpp.
// Runtime data is stored locally in the ./data directory.

#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <commctrl.h>
#include <shellapi.h>
#include <algorithm>
#include <cctype>
#include <cmath>
#include <fstream>
#include <iomanip>
#include <list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

// GCC/MinGW links common controls through the build command.

// ============================================================================
// CORE DATA MODELS
// ============================================================================
struct Train {
    int id = 0;
    std::string trainNumber;
    std::string trainName;
    std::string source;
    std::string destination;
    std::string departureTime;
    std::string arrivalTime;
    int totalSeats = 0;
    int availableSeats = 0;
    double ticketPrice = 0.0;
    std::string status = "ACTIVE";
};

struct Booking {
    std::string bookingId;
    int trainId = 0;
    std::string trainNumber;
    std::string passengerName;
    int age = 0;
    std::string gender;
    std::string phone;
    std::string journeyDate;
    std::string seatNumber;
    double fare = 0.0;
    std::string status = "CONFIRMED";
};

struct WaitlistRequest {
    std::string requestId;
    int trainId = 0;
    std::string trainNumber;
    std::string passengerName;
    int age = 0;
    std::string gender;
    std::string phone;
    std::string journeyDate;
    int priority = 3; // 1 = VIP, 2 = Senior, 3 = Regular
};

struct ScheduleEvent {
    int trainId = 0;
    std::string trainNumber;
    std::string trainName;
    std::string departureTime;
    std::string platform;
    int delayMinutes = 0;
};

// ============================================================================
// HASH TABLES & ANALYTICS
// ============================================================================
class HashingAndAnalytics {
private:
    struct KV { std::string key; Booking val; };
    std::vector<std::list<KV>> chainBuckets;

    struct Slot {
        std::string key;
        int trainIdx = -1;
        bool occupied = false;
        bool deleted = false;
    };
    std::vector<Slot> openTable;

    size_t hashStr(const std::string& s, size_t mod) const {
        size_t h = 1469598103934665603ULL;
        for (unsigned char c : s) { h ^= c; h *= 1099511628211ULL; }
        return h % mod;
    }

public:
    HashingAndAnalytics(size_t chainCap = 101, size_t openCap = 127)
        : chainBuckets(chainCap), openTable(openCap) {}

    void clear() {
        for (auto& b : chainBuckets) b.clear();
        for (auto& s : openTable) { s.occupied = false; s.deleted = false; s.trainIdx = -1; }
    }

    void putBookingChain(const std::string& id, const Booking& b) {
        size_t idx = hashStr(id, chainBuckets.size());
        for (auto& e : chainBuckets[idx]) {
            if (e.key == id) { e.val = b; return; }
        }
        chainBuckets[idx].push_back({id, b});
    }

    Booking* getBookingChain(const std::string& id) {
        size_t idx = hashStr(id, chainBuckets.size());
        for (auto& e : chainBuckets[idx]) {
            if (e.key == id) return &e.val;
        }
        return nullptr;
    }

    void putTrainOpen(const std::string& trainNo, int idxVal) {
        size_t h = hashStr(trainNo, openTable.size());
        size_t firstTomb = openTable.size();
        for (size_t i = 0; i < openTable.size(); ++i) {
            size_t pos = (h + i) % openTable.size();
            if (openTable[pos].occupied && !openTable[pos].deleted && openTable[pos].key == trainNo) {
                openTable[pos].trainIdx = idxVal;
                return;
            }
            if (openTable[pos].deleted && firstTomb == openTable.size()) firstTomb = pos;
            if (!openTable[pos].occupied) {
                size_t target = (firstTomb != openTable.size()) ? firstTomb : pos;
                openTable[target] = {trainNo, idxVal, true, false};
                return;
            }
        }
        if (firstTomb != openTable.size()) openTable[firstTomb] = {trainNo, idxVal, true, false};
    }

    int getTrainIndexOpen(const std::string& trainNo) const {
        size_t h = hashStr(trainNo, openTable.size());
        for (size_t i = 0; i < openTable.size(); ++i) {
            size_t pos = (h + i) % openTable.size();
            if (!openTable[pos].occupied && !openTable[pos].deleted) return -1;
            if (openTable[pos].occupied && !openTable[pos].deleted && openTable[pos].key == trainNo) {
                return openTable[pos].trainIdx;
            }
        }
        return -1;
    }
};

// ============================================================================
// LINKED LISTS (SINGLY, DOUBLY, CIRCULAR)
// ============================================================================
class LinkedListManager {
public:
    struct SNode { Booking data; SNode* next; explicit SNode(const Booking& b) : data(b), next(nullptr) {} };
    struct DNode { std::string station; DNode* prev; DNode* next; explicit DNode(const std::string& s) : station(s), prev(nullptr), next(nullptr) {} };
    struct CNode { std::string crew; CNode* next; explicit CNode(const std::string& c) : crew(c), next(nullptr) {} };

private:
    SNode* sHead = nullptr; SNode* sTail = nullptr; size_t sCount = 0;
    DNode* dHead = nullptr; DNode* dTail = nullptr;
    CNode* cHead = nullptr;

public:
    ~LinkedListManager() { clearAll(); }

    void pushBooking(const Booking& b) {
        SNode* n = new SNode(b);
        if (!sHead) sHead = sTail = n;
        else { sTail->next = n; sTail = n; }
        ++sCount;
    }

    Booking* findBooking(const std::string& id) {
        for (SNode* cur = sHead; cur; cur = cur->next) {
            if (cur->data.bookingId == id) return &cur->data;
        }
        return nullptr;
    }

    std::vector<Booking> toBookingVector() const {
        std::vector<Booking> out;
        out.reserve(sCount);
        for (SNode* cur = sHead; cur; cur = cur->next) out.push_back(cur->data);
        return out;
    }

    void pushStation(const std::string& st) {
        DNode* n = new DNode(st);
        if (!dHead) dHead = dTail = n;
        else { dTail->next = n; n->prev = dTail; dTail = n; }
    }

    std::vector<std::string> stationsForward() const {
        std::vector<std::string> out;
        for (DNode* cur = dHead; cur; cur = cur->next) out.push_back(cur->station);
        return out;
    }

    void addCrewShift(const std::string& crew) {
        CNode* n = new CNode(crew);
        if (!cHead) { cHead = n; n->next = cHead; return; }
        CNode* cur = cHead;
        while (cur->next != cHead) cur = cur->next;
        cur->next = n; n->next = cHead;
    }

    std::vector<std::string> crewCycle(size_t steps) const {
        std::vector<std::string> out;
        if (!cHead) return out;
        CNode* cur = cHead;
        for (size_t i = 0; i < steps; ++i) { out.push_back(cur->crew); cur = cur->next; }
        return out;
    }

    void clearBookings() {
        while (sHead) { SNode* tmp = sHead; sHead = sHead->next; delete tmp; }
        sTail = nullptr; sCount = 0;
    }

    void clearAll() {
        clearBookings();
        while (dHead) { DNode* tmp = dHead; dHead = dHead->next; delete tmp; }
        dTail = nullptr;
        if (cHead) {
            CNode* cur = cHead->next;
            while (cur != cHead) { CNode* tmp = cur; cur = cur->next; delete tmp; }
            delete cHead; cHead = nullptr;
        }
    }
};

// ============================================================================
// STACK, QUEUE, AVL, MIN-HEAP & PRIORITY QUEUE
// ============================================================================
class UndoStack {
private:
    struct Node { std::string id; Node* next; };
    Node* topN = nullptr;
    size_t cnt = 0;
public:
    ~UndoStack() { clear(); }
    void push(const std::string& id) { topN = new Node{id, topN}; ++cnt; }
    std::string pop() {
        if (!topN) throw std::runtime_error("Empty");
        Node* tmp = topN; std::string id = tmp->id; topN = topN->next; delete tmp; --cnt; return id;
    }
    bool empty() const { return topN == nullptr; }
    const std::string& top() const { if (!topN) throw std::runtime_error("Empty"); return topN->id; }
    size_t size() const { return cnt; }
    void clear() { while (!empty()) pop(); }
};

class WaitlistQueue {
private:
    struct QNode { WaitlistRequest req; QNode* next; };
    QNode* frontN = nullptr; QNode* rearN = nullptr; size_t cnt = 0;
public:
    ~WaitlistQueue() { clear(); }
    void enqueue(const WaitlistRequest& r) {
        QNode* n = new QNode{r, nullptr};
        if (!rearN) frontN = rearN = n; else { rearN->next = n; rearN = n; }
        ++cnt;
    }
    WaitlistRequest dequeue() {
        if (!frontN) throw std::runtime_error("Empty");
        QNode* tmp = frontN; WaitlistRequest r = tmp->req; frontN = frontN->next;
        if (!frontN) { rearN = nullptr; }
        delete tmp; --cnt; return r;
    }
    std::vector<WaitlistRequest> toVector() const {
        std::vector<WaitlistRequest> out;
        for (QNode* cur = frontN; cur; cur = cur->next) out.push_back(cur->req);
        return out;
    }
    bool empty() const { return frontN == nullptr; }
    size_t size() const { return cnt; }
    void clear() { while (!empty()) dequeue(); }
};

class TrainAVL {
private:
    struct Node {
        Train data; Node* left = nullptr; Node* right = nullptr; int height = 1;
        explicit Node(const Train& t) : data(t) {}
    };
    Node* root = nullptr;
    static int h(Node* n) { return n ? n->height : 0; }
    static int bf(Node* n) { return n ? h(n->left) - h(n->right) : 0; }
    static void upd(Node* n) { if (n) n->height = 1 + std::max(h(n->left), h(n->right)); }
    static Node* rotR(Node* y) { Node* x = y->left; Node* T2 = x->right; x->right = y; y->left = T2; upd(y); upd(x); return x; }
    static Node* rotL(Node* x) { Node* y = x->right; Node* T2 = y->left; y->left = x; x->right = T2; upd(x); upd(y); return y; }
    Node* ins(Node* n, const Train& t) {
        if (!n) return new Node(t);
        if (t.trainNumber < n->data.trainNumber) n->left = ins(n->left, t);
        else if (t.trainNumber > n->data.trainNumber) n->right = ins(n->right, t);
        else { n->data = t; return n; }
        upd(n); int b = bf(n);
        if (b > 1 && t.trainNumber < n->left->data.trainNumber) return rotR(n);
        if (b < -1 && t.trainNumber > n->right->data.trainNumber) return rotL(n);
        if (b > 1 && t.trainNumber > n->left->data.trainNumber) { n->left = rotL(n->left); return rotR(n); }
        if (b < -1 && t.trainNumber < n->right->data.trainNumber) { n->right = rotR(n->right); return rotL(n); }
        return n;
    }
    void inRec(Node* n, std::vector<Train>& o) const { if (!n) return; inRec(n->left, o); o.push_back(n->data); inRec(n->right, o); }
    void clr(Node* n) { if (!n) return; clr(n->left); clr(n->right); delete n; }
public:
    ~TrainAVL() { clr(root); }
    void clear() { clr(root); root = nullptr; }
    void insertOrUpdate(const Train& t) { root = ins(root, t); }
    std::vector<Train> inorder() const { std::vector<Train> o; inRec(root, o); return o; }
    int height() const { return h(root); }
};

class DepartureMinHeap {
private:
    std::vector<ScheduleEvent> heap;
    void up(size_t i) {
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (heap[i].departureTime >= heap[p].departureTime) break;
            std::swap(heap[i], heap[p]); i = p;
        }
    }
    void down(size_t i) {
        size_t n = heap.size();
        while (true) {
            size_t l = 2*i+1, r = 2*i+2, s = i;
            if (l < n && heap[l].departureTime < heap[s].departureTime) s = l;
            if (r < n && heap[r].departureTime < heap[s].departureTime) s = r;
            if (s == i) break;
            std::swap(heap[i], heap[s]); i = s;
        }
    }
public:
    void clear() { heap.clear(); }
    void push(const ScheduleEvent& e) { heap.push_back(e); up(heap.size() - 1); }
    ScheduleEvent pop() {
        ScheduleEvent top = heap.front(); heap.front() = heap.back(); heap.pop_back();
        if (!heap.empty()) down(0);
        return top;
    }
    bool empty() const { return heap.empty(); }
};

class RequestPriorityQueue {
private:
    std::vector<WaitlistRequest> pq;
    static bool higher(const WaitlistRequest& a, const WaitlistRequest& b) {
        if (a.priority != b.priority) return a.priority < b.priority;
        return a.requestId < b.requestId;
    }
    void up(size_t i) {
        while (i > 0) {
            size_t p = (i - 1) / 2;
            if (!higher(pq[i], pq[p])) break;
            std::swap(pq[i], pq[p]); i = p;
        }
    }
    void down(size_t i) {
        size_t n = pq.size();
        while (true) {
            size_t l = 2*i+1, r = 2*i+2, s = i;
            if (l < n && higher(pq[l], pq[s])) s = l;
            if (r < n && higher(pq[r], pq[s])) s = r;
            if (s == i) break;
            std::swap(pq[i], pq[s]); i = s;
        }
    }
public:
    void clear() { pq.clear(); }
    void push(const WaitlistRequest& r) { pq.push_back(r); up(pq.size() - 1); }
    WaitlistRequest pop() {
        WaitlistRequest top = pq.front(); pq.front() = pq.back(); pq.pop_back();
        if (!pq.empty()) down(0);
        return top;
    }
    std::vector<WaitlistRequest> snapshot() const {
        RequestPriorityQueue copy = *this;
        std::vector<WaitlistRequest> out;
        while (!copy.empty()) out.push_back(copy.pop());
        return out;
    }
    bool empty() const { return pq.empty(); }
    size_t size() const { return pq.size(); }
};

// ============================================================================
// SAFE PARSERS & HELPERS
// ============================================================================
static std::string trim(const std::string& s) {
    size_t a = s.find_first_not_of(" \t\r\n");
    if (a == std::string::npos) return "";
    size_t b = s.find_last_not_of(" \t\r\n");
    return s.substr(a, b - a + 1);
}

static bool parseInt(const std::string& s, int& out) {
    std::string t = trim(s);
    if (t.empty()) return false;
    try {
        size_t idx = 0;
        int v = std::stoi(t, &idx);
        if (idx != t.size()) return false;
        out = v;
        return true;
    } catch (...) { return false; }
}

static std::string lowerCopy(std::string s) {
    std::transform(s.begin(), s.end(), s.begin(),
        [](unsigned char c) { return static_cast<char>(std::tolower(c)); });
    return s;
}

static bool validPhone(const std::string& raw) {
    std::string s = trim(raw);
    if (s.size() != 10) return false;
    return std::all_of(s.begin(), s.end(), [](unsigned char c) { return std::isdigit(c); });
}

static bool validDate(const std::string& s) {
    if (s.size() != 10 || s[4] != '-' || s[7] != '-') return false;
    for (size_t i = 0; i < s.size(); ++i)
        if (i != 4 && i != 7 && !std::isdigit(static_cast<unsigned char>(s[i]))) return false;
    int y = 0, m = 0, d = 0;
    if (!parseInt(s.substr(0, 4), y) || !parseInt(s.substr(5, 2), m) ||
        !parseInt(s.substr(8, 2), d) || m < 1 || m > 12) return false;
    SYSTEMTIME today{};
    GetLocalTime(&today);
    if (y < static_cast<int>(today.wYear) ||
        (y == today.wYear && m < static_cast<int>(today.wMonth)) ||
        (y == today.wYear && m == today.wMonth && d < static_cast<int>(today.wDay))) return false;
    const int monthDays[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    int maxDay = monthDays[m - 1];
    bool leap = (y % 400 == 0) || (y % 4 == 0 && y % 100 != 0);
    if (m == 2 && leap) maxDay = 29;
    return d >= 1 && d <= maxDay;
}


static std::string dateAfterDays(int days) {
    SYSTEMTIME now{};
    GetLocalTime(&now);
    FILETIME ft{};
    SystemTimeToFileTime(&now, &ft);
    ULARGE_INTEGER ticks{};
    ticks.LowPart = ft.dwLowDateTime;
    ticks.HighPart = ft.dwHighDateTime;
    ticks.QuadPart += static_cast<ULONGLONG>(days) * 864000000000ULL;
    ft.dwLowDateTime = ticks.LowPart;
    ft.dwHighDateTime = ticks.HighPart;
    SYSTEMTIME target{};
    FileTimeToSystemTime(&ft, &target);
    std::ostringstream out;
    out << std::setfill('0') << std::setw(4) << target.wYear << "-"
        << std::setw(2) << target.wMonth << "-" << std::setw(2) << target.wDay;
    return out.str();
}

static bool parseDouble(const std::string& s, double& out) {
    std::string t = trim(s);
    if (t.empty()) return false;
    try {
        size_t idx = 0;
        double v = std::stod(t, &idx);
        if (idx != t.size()) return false;
        out = v;
        return true;
    } catch (...) { return false; }
}

// ============================================================================
// APPLICATION CONTROLLER
// ============================================================================
class RailwayAppController {
private:
    std::vector<Train> trains;
    HashingAndAnalytics hashEngine;
    LinkedListManager listMgr;
    UndoStack undoStack;
    WaitlistQueue fifoQueue;
    TrainAVL trainAVL;
    DepartureMinHeap depHeap;
    RequestPriorityQueue pq;

    int nextTrainId = 1;
    int nextBookingSeq = 1001;
    int nextReqSeq = 101;

    static std::string escapeCsv(const std::string& s) {
        std::string out = s;
        for (char& c : out) if (c == ',' || c == '\n' || c == '\r') c = ' ';
        return out;
    }
    static std::vector<std::string> splitCsv(const std::string& line) {
        std::vector<std::string> parts; std::stringstream ss(line); std::string item;
        while (std::getline(ss, item, ',')) parts.push_back(item);
        return parts;
    }
    std::string genBookingId() { return "RMS-2026-" + std::to_string(nextBookingSeq++); }
    std::string genReqId() { return "REQ-2026-" + std::to_string(nextReqSeq++); }

    // Append-only operational audit trail. It is intentionally separate from
    // the current-state CSV files so important actions remain reviewable.
    void logAudit(const std::string& action, const std::string& details) const {
        CreateDirectoryW(L"data", nullptr);
        std::ofstream log("data/audit.log", std::ios::app);
        if (!log) return;
        SYSTEMTIME now{};
        GetLocalTime(&now);
        log << std::setfill('0') << std::setw(4) << now.wYear << '-'
            << std::setw(2) << now.wMonth << '-' << std::setw(2) << now.wDay << ' '
            << std::setw(2) << now.wHour << ':' << std::setw(2) << now.wMinute << ':'
            << std::setw(2) << now.wSecond << " | " << action << " | ";
        for (char c : details) log << ((c == '\n' || c == '\r') ? ' ' : c);
        log << '\n';
    }

    void rebuildIndexes() {
        hashEngine.clear(); trainAVL.clear(); depHeap.clear();
        for (size_t i = 0; i < trains.size(); ++i) {
            hashEngine.putTrainOpen(trains[i].trainNumber, static_cast<int>(i));
            trainAVL.insertOrUpdate(trains[i]);
            if (trains[i].status != "CANCELLED") {
                depHeap.push({trains[i].id, trains[i].trainNumber, trains[i].trainName,
                              trains[i].departureTime, "PF-" + std::to_string((trains[i].id % 8) + 1),
                              trains[i].status == "DELAYED" ? 25 : 0});
            }
        }
        for (const auto& b : listMgr.toBookingVector()) hashEngine.putBookingChain(b.bookingId, b);
    }

    void syncQueuesToFifo() {
        // Keep FIFO queue mirrored to PQ remaining items on save
        fifoQueue.clear();
        for (const auto& r : pq.snapshot()) fifoQueue.enqueue(r);
    }

    void seedData() {
        trains = {
            {1, "12723", "Telangana Express", "Hyderabad Deccan", "New Delhi", "06:00", "07:40", 120, 120, 1450.0, "ACTIVE"},
            {2, "12727", "Godavari Express", "Visakhapatnam", "Hyderabad Deccan", "17:20", "06:15", 100, 100, 920.0, "ACTIVE"},
            {3, "12951", "Mumbai Rajdhani", "Mumbai Central", "New Delhi", "17:00", "08:32", 140, 140, 2850.0, "ACTIVE"},
            {4, "12627", "Karnataka Express", "Bengaluru City", "New Delhi", "19:20", "09:00", 150, 150, 1980.0, "DELAYED"},
            {5, "22436", "Vande Bharat Express", "New Delhi", "Varanasi Jn", "06:00", "14:00", 80, 0, 1750.0, "ACTIVE"}
        };
        nextTrainId = 6;
        rebuildIndexes();
        std::string err, reqId; Booking b;
        bookTicket("12723", "Aarav Sharma", 32, "Male", "9876543210", dateAfterDays(0), b, err);
        bookTicket("12727", "Rohan Mehta", 41, "Male", "9876543212", dateAfterDays(1), b, err);
        enqueueRequest("12723", "Emergency Medical Team", 38, "Male", "9988776644", dateAfterDays(0), 1, reqId, err);
        enqueueRequest("12951", "Senior Citizen Rao", 68, "Male", "9988776633", dateAfterDays(2), 2, reqId, err);
    }

public:
    RailwayAppController() {
        listMgr.pushStation("Hyderabad Deccan");
        listMgr.pushStation("Kazipet Jn");
        listMgr.pushStation("Nagpur");
        listMgr.pushStation("Bhopal Jn");
        listMgr.pushStation("New Delhi");
        listMgr.addCrewShift("Crew-Alpha");
        listMgr.addCrewShift("Crew-Beta");
        listMgr.addCrewShift("Crew-Gamma");
        loadAll();
        if (trains.empty()) { seedData(); saveAll(); }
    }

    void loadAll() {
        trains.clear(); listMgr.clearBookings(); fifoQueue.clear(); pq.clear();
        std::ifstream tf("data/trains.csv");
        if (tf.is_open()) {
            std::string line; std::getline(tf, line);
            while (std::getline(tf, line)) {
                auto p = splitCsv(line);
                if (p.size() >= 11) {
                    int id = 0, ts = 0, av = 0; double fare = 0.0;
                    if (parseInt(p[0], id) && parseInt(p[7], ts) && parseInt(p[8], av) && parseDouble(p[9], fare)) {
                        trains.push_back({id, p[1], p[2], p[3], p[4], p[5], p[6], ts, av, fare, p[10]});
                        nextTrainId = std::max(nextTrainId, id + 1);
                    }
                }
            }
        }
        rebuildIndexes();
        std::ifstream bf("data/bookings.csv");
        if (bf.is_open()) {
            std::string line; std::getline(bf, line);
            while (std::getline(bf, line)) {
                auto p = splitCsv(line);
                if (p.size() >= 11) {
                    int tid = 0, age = 0; double fare = 0.0;
                    if (parseInt(p[1], tid) && parseInt(p[4], age) && parseDouble(p[9], fare)) {
                        Booking b{p[0], tid, p[2], p[3], age, p[5], p[6], p[7], p[8], fare, p[10]};
                        listMgr.pushBooking(b); hashEngine.putBookingChain(b.bookingId, b); ++nextBookingSeq;
                    }
                }
            }
        }
        std::ifstream qf("data/queue.csv");
        if (qf.is_open()) {
            std::string line; std::getline(qf, line);
            while (std::getline(qf, line)) {
                auto p = splitCsv(line);
                if (p.size() >= 8) {
                    int tid = 0, age = 0, prio = 3;
                    if (parseInt(p[1], tid) && parseInt(p[3], age) && parseInt(p[7], prio)) {
                        Train* tr = findTrainById(tid);
                        WaitlistRequest r{p[0], tid, tr ? tr->trainNumber : "", p[2], age, p[4], p[5], p[6], prio};
                        fifoQueue.enqueue(r); pq.push(r); ++nextReqSeq;
                    }
                }
            }
        }
        // Preserve monotonic identifiers even after waitlist requests are dispatched.
        std::ifstream cf("data/counters.txt");
        int savedTrain = 1, savedBooking = 1001, savedRequest = 101;
        if (cf >> savedTrain >> savedBooking >> savedRequest) {
            nextTrainId = std::max(nextTrainId, savedTrain);
            nextBookingSeq = std::max(nextBookingSeq, savedBooking);
            nextReqSeq = std::max(nextReqSeq, savedRequest);
        }
    }

    void saveAll() const {
        CreateDirectoryW(L"data", nullptr);
        {
            std::ofstream tf("data/trains.csv");
            tf << "id,trainNumber,trainName,source,destination,departureTime,arrivalTime,totalSeats,availableSeats,ticketPrice,status\n";
            for (const auto& t : trains)
                tf << t.id << "," << escapeCsv(t.trainNumber) << "," << escapeCsv(t.trainName) << ","
                   << escapeCsv(t.source) << "," << escapeCsv(t.destination) << ","
                   << escapeCsv(t.departureTime) << "," << escapeCsv(t.arrivalTime) << ","
                   << t.totalSeats << "," << t.availableSeats << "," << std::fixed << std::setprecision(2)
                   << t.ticketPrice << "," << t.status << "\n";
        }
        {
            std::ofstream bf("data/bookings.csv");
            bf << "bookingId,trainId,trainNumber,passengerName,age,gender,phone,journeyDate,seatNumber,fare,status\n";
            for (const auto& b : listMgr.toBookingVector())
                bf << b.bookingId << "," << b.trainId << "," << escapeCsv(b.trainNumber) << ","
                   << escapeCsv(b.passengerName) << "," << b.age << "," << escapeCsv(b.gender) << ","
                   << escapeCsv(b.phone) << "," << escapeCsv(b.journeyDate) << ","
                   << escapeCsv(b.seatNumber) << "," << std::fixed << std::setprecision(2)
                   << b.fare << "," << b.status << "\n";
        }
        {
            std::ofstream qf("data/queue.csv");
            qf << "requestId,trainId,passengerName,age,gender,phone,journeyDate,priority\n";
            for (const auto& r : fifoQueue.toVector())
                qf << r.requestId << "," << r.trainId << "," << escapeCsv(r.passengerName) << ","
                   << r.age << "," << escapeCsv(r.gender) << "," << escapeCsv(r.phone) << ","
                   << escapeCsv(r.journeyDate) << "," << r.priority << "\n";
        }
        {
            std::ofstream cf("data/counters.txt");
            cf << nextTrainId << " " << nextBookingSeq << " " << nextReqSeq << "\n";
        }
    }

    std::vector<Train> getTrainsSorted() const { return trainAVL.inorder(); }
    std::vector<Booking> getBookings() const { return listMgr.toBookingVector(); }
    std::vector<WaitlistRequest> getPriorityQueueSnapshot() const { return pq.snapshot(); }
    std::vector<ScheduleEvent> getDepartures() const {
        DepartureMinHeap c = depHeap; std::vector<ScheduleEvent> out;
        while (!c.empty()) out.push_back(c.pop());
        return out;
    }

    Train* findTrain(const std::string& no) {
        int idx = hashEngine.getTrainIndexOpen(trim(no));
        if (idx < 0 || static_cast<size_t>(idx) >= trains.size()) return nullptr;
        return &trains[idx];
    }
    Train* findTrainById(int id) {
        for (auto& t : trains) if (t.id == id) return &t;
        return nullptr;
    }

    bool addTrain(const Train& t, std::string& err) {
        std::string tn = trim(t.trainNumber);
        if (tn.empty()) { err = "Train number is required."; return false; }
        if (trim(t.trainName).empty()) { err = "Train name is required."; return false; }
        if (findTrain(tn)) { err = "Train number already exists."; return false; }
        if (t.totalSeats <= 0 || t.totalSeats > 10000 ||
            !std::isfinite(t.ticketPrice) || t.ticketPrice <= 0) {
            err = "Seats must be between 1 and 10000 and fare must be a finite positive amount.";
            return false;
        }
        Train copy = t; copy.trainNumber = tn; copy.id = nextTrainId++; copy.availableSeats = copy.totalSeats;
        trains.push_back(copy); rebuildIndexes();
        logAudit("TRAIN_REGISTERED", copy.trainNumber + " / " + copy.trainName);
        saveAll(); return true;
    }

    bool bookTicket(const std::string& trainNo, const std::string& name, int age,
                    const std::string& gender, const std::string& phone,
                    const std::string& date, Booking& out, std::string& err) {
        Train* t = findTrain(trainNo);
        if (!t) { err = "Train number '" + trim(trainNo) + "' not found."; return false; }
        if (t->status == "CANCELLED") { err = "This train is cancelled and cannot accept bookings."; return false; }
        if (!validPhone(phone)) { err = "Enter a valid 10-digit mobile number."; return false; }
        if (!validDate(date)) { err = "Journey date must use YYYY-MM-DD and be a valid calendar range."; return false; }
        if (trim(name).empty()) { err = "Passenger name is required."; return false; }
        if (age <= 0 || age > 120) { err = "Age must be between 1 and 120."; return false; }
        if (t->availableSeats <= 0) { err = "No seats available on " + t->trainName + "."; return false; }
        // Allocate the first genuinely free seat. Using only (total - available)
        // can duplicate a seat after an earlier booking is cancelled.
        std::string allocatedSeat;
        const auto existingBookings = listMgr.toBookingVector();
        for (int seatIdx = 1; seatIdx <= t->totalSeats; ++seatIdx) {
            int coach = ((seatIdx - 1) / 60) + 1;
            int berth = ((seatIdx - 1) % 60) + 1;
            std::string candidate = "S" + std::to_string(coach) + "-" + std::to_string(berth);
            bool occupied = std::any_of(existingBookings.begin(), existingBookings.end(),
                [&](const Booking& existing) {
                    return existing.trainId == t->id && existing.status == "CONFIRMED" &&
                           existing.seatNumber == candidate;
                });
            if (!occupied) { allocatedSeat = candidate; break; }
        }
        if (allocatedSeat.empty()) { err = "Seat inventory is inconsistent. Please contact the administrator."; return false; }
        out = {genBookingId(), t->id, t->trainNumber, trim(name), age, gender, phone, trim(date),
               allocatedSeat, t->ticketPrice, "CONFIRMED"};
        t->availableSeats--;
        listMgr.pushBooking(out); hashEngine.putBookingChain(out.bookingId, out);
        rebuildIndexes();
        logAudit("TICKET_BOOKED", out.bookingId + " / " + out.passengerName + " / " + out.trainNumber + " / " + out.seatNumber);
        saveAll(); return true;
    }

    bool cancelBooking(const std::string& id, std::string& err) {
        std::string bid = trim(id);
        if (bid.empty()) { err = "Select a booking or enter a Booking ID."; return false; }
        Booking* b = listMgr.findBooking(bid);
        if (!b) { err = "Booking '" + bid + "' not found."; return false; }
        if (b->status == "CANCELLED") { err = "Booking is already cancelled."; return false; }
        b->status = "CANCELLED"; hashEngine.putBookingChain(b->bookingId, *b);
        if (Train* t = findTrainById(b->trainId)) t->availableSeats = std::min(t->totalSeats, t->availableSeats + 1);
        undoStack.push(b->bookingId); rebuildIndexes();
        logAudit("BOOKING_CANCELLED", b->bookingId + " / " + b->passengerName);
        saveAll(); return true;
    }

    bool undoCancel(std::string& msg) {
        if (undoStack.empty()) { msg = "No cancellations to undo."; return false; }
        std::string id = undoStack.top();
        Booking* b = listMgr.findBooking(id);
        if (!b) { undoStack.pop(); msg = "Booking not found."; return false; }
        Train* t = findTrainById(b->trainId);
        if (!t || t->availableSeats <= 0) { msg = "No seats available to restore " + id + ". The undo request is retained."; return false; }
        undoStack.pop();
        b->status = "CONFIRMED"; t->availableSeats--; hashEngine.putBookingChain(b->bookingId, *b);
        rebuildIndexes();
        logAudit("CANCELLATION_UNDONE", id);
        saveAll(); msg = "Restored booking " + id + " to CONFIRMED."; return true;
    }

    bool enqueueRequest(const std::string& trainNo, const std::string& name, int age,
                        const std::string& gender, const std::string& phone,
                        const std::string& date, int prio, std::string& reqId, std::string& err) {
        Train* t = findTrain(trainNo);
        if (!t) { err = "Train number '" + trim(trainNo) + "' not found."; return false; }
        if (t->status == "CANCELLED") { err = "This train is cancelled and cannot accept waitlist requests."; return false; }
        if (!validPhone(phone)) { err = "Enter a valid 10-digit mobile number."; return false; }
        if (!validDate(date)) { err = "Journey date must use YYYY-MM-DD."; return false; }
        if (age <= 0 || age > 120) { err = "Age must be between 1 and 120."; return false; }
        if (trim(name).empty()) { err = "Passenger name is required."; return false; }
        if (prio < 1 || prio > 3) { err = "Priority must be 1 (VIP), 2 (Senior), or 3 (Regular)."; return false; }
        WaitlistRequest r{genReqId(), t->id, t->trainNumber, trim(name), age, gender, phone, trim(date), prio};
        fifoQueue.enqueue(r); pq.push(r); reqId = r.requestId;
        logAudit("WAITLIST_ADDED", reqId + " / " + r.passengerName + " / " + r.trainNumber);
        saveAll(); return true;
    }

    bool processPriority(std::string& msg) {
        if (pq.empty()) { msg = "Priority waitlist is empty."; return false; }

        // Select the highest-priority request whose train currently has capacity.
        // Requests for full trains remain in the queue instead of being discarded.
        auto pending = pq.snapshot();
        size_t chosen = pending.size();
        for (size_t i = 0; i < pending.size(); ++i) {
            Train* t = findTrainById(pending[i].trainId);
            if (t && t->status != "CANCELLED" && t->availableSeats > 0) {
                chosen = i;
                break;
            }
        }
        if (chosen == pending.size()) {
            msg = "No waitlisted passenger can be confirmed right now. Requests for full or unavailable trains have been retained.";
            return false;
        }

        WaitlistRequest r = pending[chosen];
        pq.clear();
        for (size_t i = 0; i < pending.size(); ++i)
            if (i != chosen) pq.push(pending[i]);
        syncQueuesToFifo();

        Train* t = findTrainById(r.trainId);
        Booking b; std::string err;
        if (t && bookTicket(t->trainNumber, r.passengerName, r.age, r.gender, r.phone, r.journeyDate, b, err)) {
            msg = "WAITLIST CONFIRMED\nRequest: " + r.requestId +
                  "\nPassenger: " + r.passengerName +
                  "\nBooking: " + b.bookingId + "\nSeat: " + b.seatNumber;
            logAudit("WAITLIST_PROMOTED", r.requestId + " => " + b.bookingId + " / " + b.seatNumber);
            saveAll();
            return true;
        }

        // A validation or last-moment failure must not silently lose the request.
        pq.push(r);
        syncQueuesToFifo();
        msg = "Could not confirm " + r.requestId + ": " + err + ". Request retained.";
        saveAll();
        return false;
    }

    bool getBookingById(const std::string& id, Booking& out) const {
        for (const auto& b : listMgr.toBookingVector()) if (b.bookingId == trim(id)) { out = b; return true; }
        return false;
    }

    bool cancelWaitlistRequest(const std::string& requestId, std::string& message) {
        auto pending = pq.snapshot();
        auto it = std::find_if(pending.begin(), pending.end(), [&](const WaitlistRequest& r) { return r.requestId == trim(requestId); });
        if (it == pending.end()) { message = "Waitlist request not found."; return false; }
        pending.erase(it);
        pq.clear();
        for (const auto& r : pending) pq.push(r);
        syncQueuesToFifo();
        logAudit("WAITLIST_REMOVED", trim(requestId));
        saveAll();
        message = "Waitlist request " + trim(requestId) + " removed successfully.";
        return true;
    }

    bool updateTrainStatus(const std::string& trainNo, const std::string& status, std::string& message) {
        Train* t = findTrain(trainNo);
        if (!t) { message = "Train number not found."; return false; }
        if (status != "ACTIVE" && status != "DELAYED" && status != "CANCELLED") {
            message = "Status must be ACTIVE, DELAYED or CANCELLED."; return false;
        }
        t->status = status;
        rebuildIndexes();
        logAudit("TRAIN_STATUS_CHANGED", t->trainNumber + " => " + status);
        saveAll();
        message = "Train " + t->trainNumber + " status updated to " + status + ".";
        return true;
    }

    std::string seatMap(const std::string& trainNo) const {
        const Train* t = nullptr;
        for (const auto& item : trains) if (item.trainNumber == trim(trainNo)) { t = &item; break; }
        if (!t) return "Train not found.";
        std::ostringstream out;
        out << "SEAT AVAILABILITY — " << t->trainName << " (" << t->trainNumber << ")\n"
            << t->source << "  →  " << t->destination << "\n\n";
        auto all = listMgr.toBookingVector();
        int shown = std::min(t->totalSeats, 120);
        for (int i = 1; i <= shown; ++i) {
            int coach = ((i - 1) / 60) + 1;
            int berth = ((i - 1) % 60) + 1;
            std::string seat = "S" + std::to_string(coach) + "-" + std::to_string(berth);
            bool occupied = std::any_of(all.begin(), all.end(), [&](const Booking& b) {
                return b.trainId == t->id && b.status == "CONFIRMED" && b.seatNumber == seat;
            });
            out << seat << " : " << (occupied ? "BOOKED" : "AVAILABLE") << ((i % 3 == 0) ? "\n" : "     ");
        }
        if (t->totalSeats > shown) out << "\n... " << (t->totalSeats - shown) << " additional seats";
        out << "\n\nAvailable: " << t->availableSeats << " / " << t->totalSeats;
        return out.str();
    }

    bool exportOperationsReport(std::string& message) const {
        CreateDirectoryW(L"data", nullptr);
        std::ofstream out("data/operations_report.txt");
        if (!out) { message = "Unable to create data/operations_report.txt. Check folder permissions."; return false; }
        const auto bookings = listMgr.toBookingVector();
        const auto requests = pq.snapshot();
        out << "RAILOPS - RAILWAY OPERATIONS REPORT\n"
            << "=====================================\n\n"
            << "Active trains: " << trainCount() << "\n"
            << "Total train seats: " << totalSeatsTotal() << "\n"
            << "Available seats (current inventory): " << availableSeatsTotal() << "\n"
            << "Confirmed bookings: " << confirmedCount() << "\n"
            << "Pending waitlist requests: " << requests.size() << "\n"
            << "Confirmed booking revenue (INR): " << std::fixed << std::setprecision(2) << revenueTotal() << "\n\n"
            << "TRAIN INVENTORY\n----------------\n";
        for (const auto& t : getTrainsSorted())
            out << t.trainNumber << " | " << t.trainName << " | " << t.source << " -> " << t.destination
                << " | " << t.departureTime << " | " << t.status << " | seats " << t.availableSeats << '/' << t.totalSeats << "\n";
        out << "\nBOOKING REGISTER\n-----------------\n";
        for (const auto& b : bookings)
            out << b.bookingId << " | " << b.passengerName << " | " << b.trainNumber << " | " << b.journeyDate
                << " | " << b.seatNumber << " | " << b.status << " | INR " << std::fixed << std::setprecision(2) << b.fare << "\n";
        out << "\nWAITLIST\n---------\n";
        for (const auto& r : requests)
            out << r.requestId << " | " << r.passengerName << " | " << r.trainNumber << " | priority " << r.priority << "\n";
        message = "Operations report exported to data/operations_report.txt";
        return true;
    }

    int trainCount() const {
        return static_cast<int>(std::count_if(trains.begin(), trains.end(),
            [](const Train& t) { return t.status != "CANCELLED"; }));
    }
    int availableSeatsTotal() const { int a = 0; for (const auto& t : trains) a += t.availableSeats; return a; }
    int totalSeatsTotal() const { int s = 0; for (const auto& t : trains) s += t.totalSeats; return s; }
    int confirmedCount() const {
        int c = 0; for (const auto& b : listMgr.toBookingVector()) if (b.status == "CONFIRMED") ++c; return c;
    }
    double revenueTotal() const {
        double r = 0.0; for (const auto& b : listMgr.toBookingVector()) if (b.status == "CONFIRMED") r += b.fare; return r;
    }
    size_t queueSize() const { return pq.size(); }
    size_t undoSize() const { return undoStack.size(); }
};

// ============================================================================
// MODERN WIN32 DESKTOP GUI
// ============================================================================
enum Controls {
    IDC_TAB = 101,
    IDC_LIST = 102,
    IDC_BTN_BOOK = 104,
    IDC_BTN_CANCEL = 105,
    IDC_BTN_UNDO = 106,
    IDC_BTN_ADD_TRAIN = 107,
    IDC_BTN_QUEUE = 108,
    IDC_BTN_PROCESS = 109,
    IDC_EDIT_SEARCH = 110,
    IDC_BTN_SEARCH = 111,
    IDC_BTN_CLEAR = 112,
    IDC_NAV_TRAINS = 113,
    IDC_NAV_BOOKINGS = 114,
    IDC_NAV_WAITLIST = 115,
    IDC_NAV_DEPARTURES = 116,
    IDC_BTN_PNR = 117,
    IDC_BTN_SEATMAP = 118,
    IDC_BTN_STATUS = 119,
    IDC_BTN_REMOVE_WAIT = 120,
    IDC_BTN_REPORT = 121
};

static RailwayAppController* gCtrl = nullptr;
static HWND hTab = nullptr, hList = nullptr, hEditSearch = nullptr;
static HWND hBtnBook = nullptr, hBtnCancel = nullptr, hBtnUndo = nullptr;
static HWND hBtnAddTrain = nullptr, hBtnQueue = nullptr, hBtnProcess = nullptr;
static HWND hBtnSearch = nullptr, hBtnClear = nullptr;
static HWND hBtnPNR = nullptr, hBtnSeatMap = nullptr, hBtnStatus = nullptr, hBtnRemoveWait = nullptr, hBtnReport = nullptr;
static HWND hNav[4] = {nullptr, nullptr, nullptr, nullptr};
static HFONT hFontUI = nullptr, hFontBold = nullptr, hFontTitle = nullptr, hFontKPI = nullptr;
static HBRUSH hBrushBg = nullptr, hBrushCard = nullptr, hBrushHeader = nullptr;
static int currentTab = 0;
static std::string currentFilter;

static std::wstring toW(const std::string& s) {
    if (s.empty()) return L"";
    int len = MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, nullptr, 0);
    std::wstring w(len, L'\0');
    MultiByteToWideChar(CP_UTF8, 0, s.c_str(), -1, &w[0], len);
    if (!w.empty() && w.back() == L'\0') w.pop_back();
    return w;
}

static std::string toA(const std::wstring& w) {
    if (w.empty()) return "";
    int len = WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, nullptr, 0, nullptr, nullptr);
    std::string s(len, '\0');
    WideCharToMultiByte(CP_UTF8, 0, w.c_str(), -1, &s[0], len, nullptr, nullptr);
    if (!s.empty() && s.back() == '\0') s.pop_back();
    return s;
}

static void setCols(const std::vector<std::wstring>& cols, const std::vector<int>& widths) {
    while (ListView_DeleteColumn(hList, 0)) {}
    for (size_t i = 0; i < cols.size(); ++i) {
        LVCOLUMNW col{};
        col.mask = LVCF_TEXT | LVCF_WIDTH;
        col.pszText = const_cast<LPWSTR>(cols[i].c_str());
        col.cx = widths[i];
        ListView_InsertColumn(hList, static_cast<int>(i), &col);
    }
}

static void addRow(int r, const std::vector<std::wstring>& vals) {
    LVITEMW item{}; item.mask = LVIF_TEXT; item.iItem = r;
    item.pszText = const_cast<LPWSTR>(vals[0].c_str());
    ListView_InsertItem(hList, &item);
    for (size_t c = 1; c < vals.size(); ++c) {
        ListView_SetItemText(hList, r, static_cast<int>(c), const_cast<LPWSTR>(vals[c].c_str()));
    }
}

static void refreshView(HWND hwnd) {
    if (!gCtrl) return;
    ListView_DeleteAllItems(hList);

    if (currentTab == 0) {
        setCols({L"Train No", L"Train Name", L"Source", L"Destination", L"Departure", L"Seats (Avail/Total)", L"Fare", L"Status"},
                {95, 225, 175, 165, 90, 130, 95, 95});
        int r = 0;
        for (const auto& t : gCtrl->getTrainsSorted()) {
            if (!currentFilter.empty() &&
                lowerCopy(t.trainNumber).find(lowerCopy(currentFilter)) == std::string::npos &&
                lowerCopy(t.trainName).find(lowerCopy(currentFilter)) == std::string::npos) continue;
            addRow(r++, {toW(t.trainNumber), toW(t.trainName), toW(t.source), toW(t.destination),
                         toW(t.departureTime), toW(std::to_string(t.availableSeats) + " / " + std::to_string(t.totalSeats)),
                         toW("Rs. " + std::to_string(static_cast<int>(t.ticketPrice))), toW(t.status)});
        }
    } else if (currentTab == 1) {
        setCols({L"Booking ID", L"Train No", L"Passenger Name", L"Journey Date", L"Seat", L"Fare", L"Status"},
                {160, 100, 230, 130, 105, 110, 125});
        int r = 0;
        for (const auto& b : gCtrl->getBookings()) {
            if (!currentFilter.empty() &&
                lowerCopy(b.bookingId).find(lowerCopy(currentFilter)) == std::string::npos &&
                lowerCopy(b.passengerName).find(lowerCopy(currentFilter)) == std::string::npos) continue;
            addRow(r++, {toW(b.bookingId), toW(b.trainNumber), toW(b.passengerName), toW(b.journeyDate),
                         toW(b.seatNumber), toW("Rs. " + std::to_string(static_cast<int>(b.fare))), toW(b.status)});
        }
    } else if (currentTab == 2) {
        setCols({L"Request ID", L"Train No", L"Priority", L"Passenger Name", L"Age", L"Date", L"Phone"},
                {150, 95, 115, 220, 65, 130, 145});
        int r = 0;
        for (const auto& q : gCtrl->getPriorityQueueSnapshot()) {
            if (!currentFilter.empty() &&
                lowerCopy(q.requestId).find(lowerCopy(currentFilter)) == std::string::npos &&
                lowerCopy(q.trainNumber).find(lowerCopy(currentFilter)) == std::string::npos &&
                lowerCopy(q.passengerName).find(lowerCopy(currentFilter)) == std::string::npos) continue;
            std::string pLabel = q.priority == 1 ? "P1 - VIP" : (q.priority == 2 ? "P2 - Senior" : "P3 - Regular");
            addRow(r++, {toW(q.requestId), toW(q.trainNumber), toW(pLabel), toW(q.passengerName),
                         toW(std::to_string(q.age)), toW(q.journeyDate), toW(q.phone)});
        }
    } else {
        setCols({L"Departure", L"Train No", L"Train Name", L"Platform", L"Delay Status"},
                {115, 110, 300, 115, 130});
        int r = 0;
        for (const auto& d : gCtrl->getDepartures()) {
            if (!currentFilter.empty() &&
                lowerCopy(d.trainNumber).find(lowerCopy(currentFilter)) == std::string::npos &&
                lowerCopy(d.trainName).find(lowerCopy(currentFilter)) == std::string::npos) continue;
            addRow(r++, {toW(d.departureTime), toW(d.trainNumber), toW(d.trainName),
                         toW(d.platform), toW(d.delayMinutes > 0 ? std::to_string(d.delayMinutes) + " min delay" : "On Time")});
        }
    }
    InvalidateRect(hwnd, nullptr, FALSE);
}

// ============================================================================
// SAFE IN-MEMORY MODAL DIALOG (1 to 4 FIELDS, PROPERLY ALIGNED)
// ============================================================================
struct InputDialogData {
    std::wstring title;
    int fieldCount = 4;
    std::wstring labels[8];
    std::wstring values[8];
    bool ok = false;
};

static InputDialogData* gDlgData = nullptr;

static INT_PTR CALLBACK InputDlgProc(HWND hDlg, UINT msg, WPARAM wp, LPARAM lp) {
    if (msg == WM_INITDIALOG) {
        gDlgData = reinterpret_cast<InputDialogData*>(lp);
        SetWindowTextW(hDlg, gDlgData->title.c_str());
        for (int i = 0; i < gDlgData->fieldCount; ++i) {
            SetDlgItemTextW(hDlg, 201 + i, gDlgData->labels[i].c_str());
            SetDlgItemTextW(hDlg, 301 + i, gDlgData->values[i].c_str());
            SendDlgItemMessageW(hDlg, 201 + i, WM_SETFONT, (WPARAM)hFontUI, TRUE);
            SendDlgItemMessageW(hDlg, 301 + i, WM_SETFONT, (WPARAM)hFontUI, TRUE);
        }
        SendDlgItemMessageW(hDlg, IDOK, WM_SETFONT, (WPARAM)hFontBold, TRUE);
        SendDlgItemMessageW(hDlg, IDCANCEL, WM_SETFONT, (WPARAM)hFontUI, TRUE);
        SetFocus(GetDlgItem(hDlg, 301));
        return FALSE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDOK) {
        wchar_t buf[512]{};
        for (int i = 0; i < gDlgData->fieldCount; ++i) {
            GetDlgItemTextW(hDlg, 301 + i, buf, 512);
            gDlgData->values[i] = buf;
        }
        gDlgData->ok = true;
        EndDialog(hDlg, IDOK);
        return TRUE;
    }
    if (msg == WM_COMMAND && LOWORD(wp) == IDCANCEL) {
        EndDialog(hDlg, IDCANCEL);
        return TRUE;
    }
    return FALSE;
}

static bool showDialog(HWND owner, InputDialogData& d) {
    std::vector<unsigned char> mem(4096, 0);
    unsigned char* p = mem.data();
    auto align4 = [&]() {
        uintptr_t off = reinterpret_cast<uintptr_t>(p) - reinterpret_cast<uintptr_t>(mem.data());
        size_t pad = (4 - (off % 4)) % 4;
        p += pad;
    };
    auto writeW = [&](const std::wstring& s) {
        size_t bytes = (s.size() + 1) * sizeof(wchar_t);
        memcpy(p, s.c_str(), bytes);
        p += bytes;
    };

    auto* dt = reinterpret_cast<DLGTEMPLATE*>(p);
    dt->style = DS_MODALFRAME | DS_CENTER | WS_POPUP | WS_CAPTION | WS_SYSMENU;
    dt->cdit = static_cast<WORD>(d.fieldCount * 2 + 2);
    dt->cx = 410;
    dt->cy = static_cast<short>(52 + d.fieldCount * 27);
    p += sizeof(DLGTEMPLATE);

    *reinterpret_cast<WORD*>(p) = 0; p += 2; // menu
    *reinterpret_cast<WORD*>(p) = 0; p += 2; // class
    writeW(d.title);

    auto addCtrl = [&](WORD id, DWORD style, short x, short y, short cx, short cy, WORD cls, const std::wstring& txt) {
        align4();
        auto* it = reinterpret_cast<DLGITEMTEMPLATE*>(p);
        it->style = WS_CHILD | WS_VISIBLE | style;
        it->x = x; it->y = y; it->cx = cx; it->cy = cy; it->id = id;
        p += sizeof(DLGITEMTEMPLATE);
        *reinterpret_cast<WORD*>(p) = 0xFFFF; p += 2;
        *reinterpret_cast<WORD*>(p) = cls; p += 2;
        writeW(txt);
        *reinterpret_cast<WORD*>(p) = 0; p += 2; // creation data length
    };

    for (int i = 0; i < d.fieldCount; ++i) {
        short y = static_cast<short>(12 + i * 27);
        addCtrl(static_cast<WORD>(201 + i), SS_LEFT, 12, y + 3, 150, 16, 0x0082, d.labels[i]);
        addCtrl(static_cast<WORD>(301 + i), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 168, y, 230, 19, 0x0081, L"");
    }
    short btnY = static_cast<short>(20 + d.fieldCount * 27);
    addCtrl(IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 278, btnY, 58, 20, 0x0080, L"Confirm");
    addCtrl(IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 340, btnY, 58, 20, 0x0080, L"Cancel");

    DialogBoxIndirectParamW(GetModuleHandleW(nullptr), dt, owner, InputDlgProc, reinterpret_cast<LPARAM>(&d));
    return d.ok;
}

static std::string selectedFirstCol() {
    int sel = ListView_GetNextItem(hList, -1, LVNI_SELECTED);
    if (sel < 0) return "";
    wchar_t buf[128]{};
    ListView_GetItemText(hList, sel, 0, buf, 128);
    return toA(buf);
}

static void drawCard(HDC hdc, RECT r, const wchar_t* label, const std::wstring& value, COLORREF accent) {
    HBRUSH oldB = (HBRUSH)SelectObject(hdc, hBrushCard);
    HPEN pen = CreatePen(PS_SOLID, 1, RGB(220, 226, 235));
    HPEN oldP = (HPEN)SelectObject(hdc, pen);
    RoundRect(hdc, r.left, r.top, r.right, r.bottom, 8, 8);
    SelectObject(hdc, oldP); DeleteObject(pen); SelectObject(hdc, oldB);

    RECT bar = {r.left, r.top, r.left + 5, r.bottom};
    HBRUSH ab = CreateSolidBrush(accent);
    FillRect(hdc, &bar, ab); DeleteObject(ab);

    SetBkMode(hdc, TRANSPARENT);
    SetTextColor(hdc, RGB(100, 116, 139));
    SelectObject(hdc, hFontUI);
    RECT rl = {r.left + 14, r.top + 8, r.right - 8, r.top + 26};
    DrawTextW(hdc, label, -1, &rl, DT_LEFT | DT_SINGLELINE);

    SetTextColor(hdc, RGB(15, 23, 42));
    SelectObject(hdc, hFontKPI);
    RECT rv = {r.left + 14, r.top + 26, r.right - 8, r.bottom - 6};
    DrawTextW(hdc, value.c_str(), -1, &rv, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
}

LRESULT CALLBACK WndProc(HWND hwnd, UINT msg, WPARAM wp, LPARAM lp) {
    switch (msg) {
        case WM_CREATE: {
            hBrushBg = CreateSolidBrush(RGB(241, 245, 249));
            hBrushCard = CreateSolidBrush(RGB(255, 255, 255));
            hBrushHeader = CreateSolidBrush(RGB(15, 23, 42));

            hFontUI = CreateFontW(-14, 0, 0, 0, FW_NORMAL, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            hFontBold = CreateFontW(-14, 0, 0, 0, FW_SEMIBOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            hFontTitle = CreateFontW(-20, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");
            hFontKPI = CreateFontW(-18, 0, 0, 0, FW_BOLD, 0, 0, 0, DEFAULT_CHARSET, 0, 0, CLEARTYPE_QUALITY, 0, L"Segoe UI");

            hTab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_CLIPSIBLINGS,
                                   220, 154, 1068, 30, hwnd, (HMENU)IDC_TAB, nullptr, nullptr);
            SendMessageW(hTab, WM_SETFONT, (WPARAM)hFontBold, TRUE);
            const int navIds[4] = {IDC_NAV_TRAINS, IDC_NAV_BOOKINGS, IDC_NAV_WAITLIST, IDC_NAV_DEPARTURES};
            const wchar_t* navLabels[4] = {L"  Train Search & Directory", L"  Bookings / PNR Ledger", L"  Waiting List", L"  Train Departure Board"};
            for (int i = 0; i < 4; ++i) {
                hNav[i] = CreateWindowExW(0, L"BUTTON", navLabels[i], WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON | WS_TABSTOP,
                    18, 126 + i * 52, 184, 40, hwnd, (HMENU)(INT_PTR)navIds[i], nullptr, nullptr);
                SendMessageW(hNav[i], WM_SETFONT, (WPARAM)hFontBold, TRUE);
            }
            SetWindowTextW(hNav[0], L"▶  Train Directory");
            const wchar_t* tabs[4] = {L"Trains (AVL Balanced)", L"Bookings Ledger", L"Priority Waitlist", L"Departures (Min-Heap)"};
            for (int i = 0; i < 4; ++i) {
                TCITEMW ti{}; ti.mask = TCIF_TEXT; ti.pszText = const_cast<LPWSTR>(tabs[i]);
                TabCtrl_InsertItem(hTab, i, &ti);
            }

            hList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                    WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                    220, 190, 1068, 388, hwnd, (HMENU)IDC_LIST, nullptr, nullptr);
            SendMessageW(hList, WM_SETFONT, (WPARAM)hFontUI, TRUE);
            ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

            int y = 650;
            hBtnBook = CreateWindowExW(0, L"BUTTON", L"+ Book Ticket", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 220, y, 128, 36, hwnd, (HMENU)IDC_BTN_BOOK, nullptr, nullptr);
            hBtnCancel = CreateWindowExW(0, L"BUTTON", L"Cancel Booking", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 356, y, 128, 36, hwnd, (HMENU)IDC_BTN_CANCEL, nullptr, nullptr);
            hBtnUndo = CreateWindowExW(0, L"BUTTON", L"Undo Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 492, y, 112, 36, hwnd, (HMENU)IDC_BTN_UNDO, nullptr, nullptr);
            hBtnAddTrain = CreateWindowExW(0, L"BUTTON", L"+ Add Train", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 612, y, 112, 36, hwnd, (HMENU)IDC_BTN_ADD_TRAIN, nullptr, nullptr);
            hBtnQueue = CreateWindowExW(0, L"BUTTON", L"Add Waitlist", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 732, y, 120, 36, hwnd, (HMENU)IDC_BTN_QUEUE, nullptr, nullptr);
            hBtnProcess = CreateWindowExW(0, L"BUTTON", L"Dispatch Next", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 860, y, 124, 36, hwnd, (HMENU)IDC_BTN_PROCESS, nullptr, nullptr);

            hEditSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 994, y + 4, 170, 28, hwnd, (HMENU)IDC_EDIT_SEARCH, nullptr, nullptr);
            hBtnSearch = CreateWindowExW(0, L"BUTTON", L"Search", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 1172, y + 3, 72, 32, hwnd, (HMENU)IDC_BTN_SEARCH, nullptr, nullptr);
            hBtnClear = CreateWindowExW(0, L"BUTTON", L"Clear", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 1250, y + 3, 64, 32, hwnd, (HMENU)IDC_BTN_CLEAR, nullptr, nullptr);
            hBtnPNR = CreateWindowExW(0, L"BUTTON", L"PNR / Ticket Details", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 220, y + 42, 150, 34, hwnd, (HMENU)IDC_BTN_PNR, nullptr, nullptr);
            hBtnSeatMap = CreateWindowExW(0, L"BUTTON", L"Seat Availability", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 378, y + 42, 145, 34, hwnd, (HMENU)IDC_BTN_SEATMAP, nullptr, nullptr);
            hBtnStatus = CreateWindowExW(0, L"BUTTON", L"Update Train Status", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 531, y + 42, 155, 34, hwnd, (HMENU)IDC_BTN_STATUS, nullptr, nullptr);
            hBtnRemoveWait = CreateWindowExW(0, L"BUTTON", L"Remove Waitlist", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 694, y + 42, 140, 34, hwnd, (HMENU)IDC_BTN_REMOVE_WAIT, nullptr, nullptr);
            hBtnReport = CreateWindowExW(0, L"BUTTON", L"Export Reports", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 840, y + 42, 122, 34, hwnd, (HMENU)IDC_BTN_REPORT, nullptr, nullptr);

            HWND btns[] = {hBtnBook, hBtnCancel, hBtnUndo, hBtnAddTrain, hBtnQueue, hBtnProcess, hBtnSearch, hBtnClear, hBtnPNR, hBtnSeatMap, hBtnStatus, hBtnRemoveWait, hBtnReport};
            for (HWND b : btns) SendMessageW(b, WM_SETFONT, (WPARAM)hFontBold, TRUE);
            SendMessageW(hEditSearch, WM_SETFONT, (WPARAM)hFontUI, TRUE);

            refreshView(hwnd);
            return 0;
        }
        case WM_SIZE: {
            int width = LOWORD(lp);
            int height = HIWORD(lp);
            if (hTab && hList) {
                const int sidebar = 216;
                int buttonY = std::max(610, height - 112);
                int contentX = sidebar + 16;
                int contentW = std::max(520, width - contentX - 20);
                SetWindowPos(hTab, nullptr, contentX, 154, contentW, 30, SWP_NOZORDER);
                SetWindowPos(hList, nullptr, contentX, 190, contentW,
                             std::max(260, buttonY - 204), SWP_NOZORDER);
                HWND buttons[] = {hBtnBook, hBtnCancel, hBtnUndo, hBtnAddTrain, hBtnQueue, hBtnProcess};
                const int buttonX[] = {contentX, contentX + 136, contentX + 272, contentX + 392, contentX + 512, contentX + 640};
                const int buttonW[] = {128, 128, 112, 112, 120, 124};
                for (int i = 0; i < 6; ++i)
                    if (buttons[i]) SetWindowPos(buttons[i], nullptr, buttonX[i], buttonY, buttonW[i], 36, SWP_NOZORDER);
                SetWindowPos(hBtnPNR, nullptr, contentX, buttonY + 42, 150, 34, SWP_NOZORDER);
                SetWindowPos(hBtnSeatMap, nullptr, contentX + 158, buttonY + 42, 145, 34, SWP_NOZORDER);
                SetWindowPos(hBtnStatus, nullptr, contentX + 311, buttonY + 42, 155, 34, SWP_NOZORDER);
                SetWindowPos(hBtnRemoveWait, nullptr, contentX + 474, buttonY + 42, 140, 34, SWP_NOZORDER);
                SetWindowPos(hBtnReport, nullptr, contentX + 620, buttonY + 42, 122, 34, SWP_NOZORDER);
                int searchX = std::max(contentX + 630, width - 350);
                SetWindowPos(hEditSearch, nullptr, searchX, buttonY + 45, 170, 28, SWP_NOZORDER);
                SetWindowPos(hBtnSearch, nullptr, searchX + 178, buttonY + 44, 72, 32, SWP_NOZORDER);
                SetWindowPos(hBtnClear, nullptr, searchX + 256, buttonY + 44, 64, 32, SWP_NOZORDER);
                for (int i = 0; i < 4; ++i)
                    if (hNav[i]) SetWindowPos(hNav[i], nullptr, 16, 126 + i * 52, 184, 40, SWP_NOZORDER);
                InvalidateRect(hwnd, nullptr, TRUE);
            }
            return 0;
        }
        case WM_GETMINMAXINFO: {
            auto* mmi = reinterpret_cast<MINMAXINFO*>(lp);
            mmi->ptMinTrackSize.x = 1400;
            mmi->ptMinTrackSize.y = 820;
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, hBrushBg);

            RECT hdr = {0, 0, rc.right, 64};
            FillRect(hdc, &hdr, hBrushHeader);
            RECT side = {0, 64, 216, rc.bottom};
            HBRUSH sideBrush = CreateSolidBrush(RGB(24, 37, 61));
            FillRect(hdc, &side, sideBrush); DeleteObject(sideBrush);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(148, 163, 184));
            SelectObject(hdc, hFontBold);
            RECT navCaption = {20, 86, 196, 112};
            DrawTextW(hdc, L"RAILWAY SERVICES", -1, &navCaption, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 255, 255));
            SelectObject(hdc, hFontTitle);
            RECT tRect = {22, 0, rc.right - 20, 42};
            DrawTextW(hdc, L"RAILOPS  /  PASSENGER RESERVATION & RAILWAY CONTROL", -1, &tRect, DT_LEFT | DT_SINGLELINE | DT_VCENTER);
            SetTextColor(hdc, RGB(191, 205, 224));
            SelectObject(hdc, hFontUI);
            RECT subRect = {24, 39, rc.right - 20, 61};
            DrawTextW(hdc, L"BOOK TICKETS  •  MANAGE PNR  •  COACH AVAILABILITY  •  LIVE WAITLIST", -1, &subRect, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

            SetTextColor(hdc, RGB(255, 255, 255));
            SelectObject(hdc, hFontTitle);
            RECT brandRect = {18, 74, 200, 108};
            DrawTextW(hdc, L"RailOps", -1, &brandRect, DT_LEFT | DT_VCENTER | DT_SINGLELINE);
            if (gCtrl) {
                int gap = 12;
                int contentX = 232;
                int cardW = std::max(150L, (rc.right - contentX - 20 - 3 * gap) / 4);
                for (int i = 0; i < 4; ++i) {
                    int left = contentX + i * (cardW + gap);
                    RECT card{left, 78, left + cardW, 138};
                    if (i == 0) drawCard(hdc, card, L"ACTIVE TRAINS", toW(std::to_string(gCtrl->trainCount())), RGB(37, 99, 235));
                    else if (i == 1) drawCard(hdc, card, L"AVAILABLE SEATS",
                        toW(std::to_string(gCtrl->availableSeatsTotal()) + " / " + std::to_string(gCtrl->totalSeatsTotal())), RGB(16, 185, 129));
                    else if (i == 2) drawCard(hdc, card, L"CONFIRMED REVENUE",
                        toW("Rs. " + std::to_string(static_cast<int>(gCtrl->revenueTotal()))), RGB(245, 158, 11));
                    else drawCard(hdc, card, L"WAITLIST  |  UNDO STACK",
                        toW(std::to_string(gCtrl->queueSize()) + "  |  " + std::to_string(gCtrl->undoSize())), RGB(139, 92, 246));
                }
            }
            EndPaint(hwnd, &ps);
            return 0;
        }
        case WM_NOTIFY: {
            auto* nm = reinterpret_cast<NMHDR*>(lp);
            if (nm->idFrom == IDC_TAB && nm->code == TCN_SELCHANGE) {
                currentTab = TabCtrl_GetCurSel(hTab);
                currentFilter.clear();
                SetWindowTextW(hEditSearch, L"");
                refreshView(hwnd);
            }
            return 0;
        }
        case WM_COMMAND: {
            int id = LOWORD(wp);
            if (id >= IDC_NAV_TRAINS && id <= IDC_NAV_DEPARTURES) {
                currentTab = id - IDC_NAV_TRAINS;
                currentFilter.clear();
                SetWindowTextW(hEditSearch, L"");
                if (hTab) TabCtrl_SetCurSel(hTab, currentTab);
                const wchar_t* navNames[4] = {L"  Train Search & Directory", L"  Bookings / PNR Ledger", L"  Waiting List", L"  Train Departure Board"};
                for (int n = 0; n < 4; ++n) {
                    std::wstring label = (n == currentTab ? L"▶ " : L"  ");
                    label += navNames[n];
                    SetWindowTextW(hNav[n], label.c_str());
                }
                refreshView(hwnd);
                InvalidateRect(hwnd, nullptr, TRUE);
                return 0;
            }
            if (id == IDC_BTN_BOOK) {
                std::string tn = (currentTab == 0) ? selectedFirstCol() : "12723";
                if (tn.empty()) tn = "12723";
                InputDialogData d;
                d.title = L"Book Passenger Ticket"; d.fieldCount = 6;
                d.labels[0] = L"Train Number"; d.values[0] = toW(tn);
                d.labels[1] = L"Passenger Full Name"; d.values[1] = L"";
                d.labels[2] = L"Age (1-120)"; d.values[2] = L"28";
                d.labels[3] = L"Gender"; d.values[3] = L"Not specified";
                d.labels[4] = L"Mobile (10 digits)"; d.values[4] = L"";
                d.labels[5] = L"Journey Date (YYYY-MM-DD)"; d.values[5] = toW(dateAfterDays(2));
                if (showDialog(hwnd, d)) {
                    int age = 0;
                    if (!parseInt(toA(d.values[2]), age) || !validPhone(toA(d.values[4])) || !validDate(toA(d.values[5]))) {
                        MessageBoxW(hwnd, L"Enter a valid age, 10-digit mobile number and date in YYYY-MM-DD format.", L"Validation Error", MB_ICONWARNING);
                        return 0;
                    }
                    Booking b; std::string err;
                    if (gCtrl->bookTicket(toA(d.values[0]), toA(d.values[1]), age, toA(d.values[3]), toA(d.values[4]), toA(d.values[5]), b, err)) {
                        MessageBoxW(hwnd, toW("Booking Confirmed!\nID: " + b.bookingId + "\nSeat: " + b.seatNumber).c_str(), L"Success", MB_ICONINFORMATION);
                        currentTab = 1; currentFilter.clear(); TabCtrl_SetCurSel(hTab, 1); refreshView(hwnd);
                    } else {
                        MessageBoxW(hwnd, toW(err).c_str(), L"Booking Error", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_BTN_CANCEL) {
                std::string bid = (currentTab == 1) ? selectedFirstCol() : "";
                InputDialogData d;
                d.title = L"Cancel Booking"; d.fieldCount = 1;
                d.labels[0] = L"Booking ID"; d.values[0] = toW(bid);
                if (showDialog(hwnd, d)) {
                    std::string err;
                    if (gCtrl->cancelBooking(toA(d.values[0]), err)) {
                        std::string promotion;
                        bool promoted = gCtrl->processPriority(promotion);
                        std::wstring notice = L"Booking cancelled. The seat has been released to inventory.";
                        if (promoted) notice += L"\n\nNext eligible waitlist request processed:\n" + toW(promotion);
                        MessageBoxW(hwnd, notice.c_str(), L"Cancellation Processed", MB_ICONINFORMATION);
                        refreshView(hwnd);
                    } else {
                        MessageBoxW(hwnd, toW(err).c_str(), L"Cancel Error", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_BTN_UNDO) {
                std::string msg;
                bool ok = gCtrl->undoCancel(msg);
                MessageBoxW(hwnd, toW(msg).c_str(), ok ? L"Restored" : L"Undo Stack", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
                refreshView(hwnd);
            } else if (id == IDC_BTN_ADD_TRAIN) {
                InputDialogData d;
                d.title = L"Register New Train"; d.fieldCount = 8;
                d.labels[0] = L"Train Number"; d.values[0] = L"";
                d.labels[1] = L"Train Name"; d.values[1] = L"";
                d.labels[2] = L"Origin Station"; d.values[2] = L"Hyderabad Deccan";
                d.labels[3] = L"Destination Station"; d.values[3] = L"Chennai Central";
                d.labels[4] = L"Departure (HH:MM)"; d.values[4] = L"18:00";
                d.labels[5] = L"Arrival (HH:MM)"; d.values[5] = L"06:30";
                d.labels[6] = L"Total Seats"; d.values[6] = L"120";
                d.labels[7] = L"Ticket Fare (INR)"; d.values[7] = L"1500";
                if (showDialog(hwnd, d)) {
                    int seats = 0; double fare = 0.0;
                    auto validTime = [](const std::string& v) {
                        if (v.size() != 5 || v[2] != ':') return false;
                        int hh = -1, mm = -1;
                        return parseInt(v.substr(0,2), hh) && parseInt(v.substr(3,2), mm) &&
                               hh >= 0 && hh <= 23 && mm >= 0 && mm <= 59;
                    };
                    if (!parseInt(toA(d.values[6]), seats) || !parseDouble(toA(d.values[7]), fare) ||
                        !validTime(toA(d.values[4])) || !validTime(toA(d.values[5])) ||
                        trim(toA(d.values[2])).empty() || trim(toA(d.values[3])).empty()) {
                        MessageBoxW(hwnd, L"Enter valid seats, fare, stations and 24-hour times (HH:MM).", L"Validation Error", MB_ICONWARNING);
                        return 0;
                    }
                    Train t{0, toA(d.values[0]), toA(d.values[1]), toA(d.values[2]), toA(d.values[3]),
                            toA(d.values[4]), toA(d.values[5]), seats, seats, fare, "ACTIVE"};
                    std::string err;
                    if (gCtrl->addTrain(t, err)) {
                        MessageBoxW(hwnd, L"Train added successfully.", L"Success", MB_ICONINFORMATION);
                        currentTab = 0; currentFilter.clear(); TabCtrl_SetCurSel(hTab, 0); refreshView(hwnd);
                    } else {
                        MessageBoxW(hwnd, toW(err).c_str(), L"Add Train Error", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_BTN_QUEUE) {
                std::string tn = (currentTab == 0) ? selectedFirstCol() : "12723";
                if (tn.empty()) tn = "12723";
                InputDialogData d;
                d.title = L"Passenger Waitlist Registration"; d.fieldCount = 7;
                d.labels[0] = L"Train Number"; d.values[0] = toW(tn);
                d.labels[1] = L"Passenger Full Name"; d.values[1] = L"";
                d.labels[2] = L"Age"; d.values[2] = L"65";
                d.labels[3] = L"Gender"; d.values[3] = L"Not specified";
                d.labels[4] = L"Mobile (10 digits)"; d.values[4] = L"";
                d.labels[5] = L"Journey Date (YYYY-MM-DD)"; d.values[5] = toW(dateAfterDays(2));
                d.labels[6] = L"Priority (1 VIP / 2 Senior / 3 Regular)"; d.values[6] = L"1";
                if (showDialog(hwnd, d)) {
                    int age = 0, prio = 3;
                    if (!parseInt(toA(d.values[2]), age) || !parseInt(toA(d.values[6]), prio) ||
                        !validPhone(toA(d.values[4])) || !validDate(toA(d.values[5]))) {
                        MessageBoxW(hwnd, L"Enter a valid age, priority, 10-digit mobile and YYYY-MM-DD date.", L"Validation Error", MB_ICONWARNING);
                        return 0;
                    }
                    std::string reqId, err;
                    if (gCtrl->enqueueRequest(toA(d.values[0]), toA(d.values[1]), age, toA(d.values[3]), toA(d.values[4]), toA(d.values[5]), prio, reqId, err)) {
                        MessageBoxW(hwnd, toW("Queued " + reqId + " in Priority Queue.").c_str(), L"Queued", MB_ICONINFORMATION);
                        currentTab = 2; TabCtrl_SetCurSel(hTab, 2); refreshView(hwnd);
                    } else {
                        MessageBoxW(hwnd, toW(err).c_str(), L"Queue Error", MB_ICONERROR);
                    }
                }
            } else if (id == IDC_BTN_PROCESS) {
                std::string msg;
                bool ok = gCtrl->processPriority(msg);
                MessageBoxW(hwnd, toW(msg).c_str(), ok ? L"Dispatched" : L"Dispatch Notice", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
                refreshView(hwnd);
            } else if (id == IDC_BTN_PNR) {
                InputDialogData d; d.title = L"PNR / Ticket Enquiry"; d.fieldCount = 1;
                std::string selected = (currentTab == 1) ? selectedFirstCol() : "";
                d.labels[0] = L"Booking / PNR ID"; d.values[0] = toW(selected);
                if (showDialog(hwnd, d)) {
                    Booking b;
                    if (gCtrl->getBookingById(toA(d.values[0]), b)) {
                        std::string details = "PNR: " + b.bookingId + "\nPassenger: " + b.passengerName +
                            "\nTrain: " + b.trainNumber + "\nJourney: " + b.journeyDate +
                            "\nSeat: " + b.seatNumber + "\nFare: Rs. " + std::to_string(static_cast<int>(b.fare)) +
                            "\nStatus: " + b.status;
                        MessageBoxW(hwnd, toW(details).c_str(), L"Ticket Details", MB_ICONINFORMATION);
                    } else MessageBoxW(hwnd, L"No ticket found for this PNR.", L"PNR Enquiry", MB_ICONWARNING);
                }
            } else if (id == IDC_BTN_SEATMAP) {
                std::string tn = (currentTab == 0) ? selectedFirstCol() : "";
                InputDialogData d; d.title = L"Seat Availability"; d.fieldCount = 1;
                d.labels[0] = L"Train Number"; d.values[0] = toW(tn);
                if (showDialog(hwnd, d)) MessageBoxW(hwnd, toW(gCtrl->seatMap(toA(d.values[0]))).c_str(), L"Coach / Seat Availability", MB_ICONINFORMATION);
            } else if (id == IDC_BTN_STATUS) {
                InputDialogData d; d.title = L"Train Operations Status"; d.fieldCount = 2;
                d.labels[0] = L"Train Number"; d.values[0] = toW((currentTab == 0) ? selectedFirstCol() : "");
                d.labels[1] = L"New Status (ACTIVE / DELAYED / CANCELLED)"; d.values[1] = L"DELAYED";
                if (showDialog(hwnd, d)) {
                    std::string message;
                    if (gCtrl->updateTrainStatus(toA(d.values[0]), toA(d.values[1]), message)) {
                        MessageBoxW(hwnd, toW(message).c_str(), L"Train Status Updated", MB_ICONINFORMATION);
                        refreshView(hwnd);
                    } else MessageBoxW(hwnd, toW(message).c_str(), L"Status Update", MB_ICONWARNING);
                }
            } else if (id == IDC_BTN_REMOVE_WAIT) {
                std::string req = (currentTab == 2) ? selectedFirstCol() : "";
                InputDialogData d; d.title = L"Remove Waitlist Request"; d.fieldCount = 1;
                d.labels[0] = L"Request ID"; d.values[0] = toW(req);
                if (showDialog(hwnd, d)) {
                    std::string message;
                    bool ok = gCtrl->cancelWaitlistRequest(toA(d.values[0]), message);
                    MessageBoxW(hwnd, toW(message).c_str(), ok ? L"Waitlist Updated" : L"Waitlist", ok ? MB_ICONINFORMATION : MB_ICONWARNING);
                    refreshView(hwnd);
                }
            } else if (id == IDC_BTN_REPORT) {
                std::string message;
                bool ok = gCtrl->exportOperationsReport(message);
                MessageBoxW(hwnd, toW(message).c_str(), ok ? L"Report Exported" : L"Report Export Error",
                            ok ? MB_ICONINFORMATION : MB_ICONERROR);
                if (ok) ShellExecuteW(hwnd, L"open", L"data\\operations_report.txt", nullptr, nullptr, SW_SHOWNORMAL);
            } else if (id == IDC_BTN_SEARCH) {
                wchar_t buf[128]{};
                GetWindowTextW(hEditSearch, buf, 128);
                currentFilter = trim(toA(buf));
                refreshView(hwnd);
            } else if (id == IDC_BTN_CLEAR) {
                currentFilter.clear();
                SetWindowTextW(hEditSearch, L"");
                refreshView(hwnd);
            }
            return 0;
        }
        case WM_DESTROY:
            if (gCtrl) gCtrl->saveAll();
            DeleteObject(hBrushBg); DeleteObject(hBrushCard); DeleteObject(hBrushHeader);
            DeleteObject(hFontUI); DeleteObject(hFontBold); DeleteObject(hFontTitle); DeleteObject(hFontKPI);
            PostQuitMessage(0);
            return 0;
    }
    return DefWindowProcW(hwnd, msg, wp, lp);
}

int WINAPI wWinMain(HINSTANCE hInst, HINSTANCE, PWSTR, int nCmdShow) {
    INITCOMMONCONTROLSEX icc{sizeof(icc), ICC_LISTVIEW_CLASSES | ICC_TAB_CLASSES};
    InitCommonControlsEx(&icc);

    RailwayAppController ctrl;
    gCtrl = &ctrl;

    WNDCLASSW wc{};
    wc.lpfnWndProc = WndProc;
    wc.hInstance = hInst;
    wc.lpszClassName = L"RailOpsWin32ClassV2";
    wc.hCursor = LoadCursorW(nullptr, IDC_ARROW);
    RegisterClassW(&wc);

    HWND hwnd = CreateWindowExW(0, L"RailOpsWin32ClassV2", L"RailOps — Railway Management & Dispatch",
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX | WS_THICKFRAME | WS_MAXIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1480, 900,
                                nullptr, nullptr, hInst, nullptr);
    ShowWindow(hwnd, nCmdShow);
    UpdateWindow(hwnd);

    MSG msg;
    while (GetMessageW(&msg, nullptr, 0, 0)) {
        TranslateMessage(&msg);
        DispatchMessageW(&msg);
    }
    return 0;
}
