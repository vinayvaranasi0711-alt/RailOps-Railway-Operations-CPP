#define UNICODE
#define _UNICODE
#define WIN32_LEAN_AND_MEAN

#include <windows.h>
#include <commctrl.h>
#include <algorithm>
#include <fstream>
#include <iomanip>
#include <list>
#include <sstream>
#include <stdexcept>
#include <string>
#include <vector>

#pragma comment(lib, "comctl32.lib")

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
            if (!openTable[pos].occupied) {
                if (openTable[pos].deleted && firstTomb == openTable.size()) firstTomb = pos;
                size_t target = (firstTomb != openTable.size()) ? firstTomb : pos;
                openTable[target] = {trainNo, idxVal, true, false};
                return;
            }
            if (openTable[pos].key == trainNo && !openTable[pos].deleted) {
                openTable[pos].trainIdx = idxVal;
                return;
            }
        }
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
        if (!frontN) rearN = nullptr; delete tmp; --cnt; return r;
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
        bookTicket("12723", "Aarav Sharma", 32, "Male", "9876543210", "2026-12-28", b, err);
        bookTicket("12727", "Rohan Mehta", 41, "Male", "9876543212", "2026-12-29", b, err);
        enqueueRequest("12723", "Emergency Medical Team", 38, "Male", "9988776644", "2026-12-28", 1, reqId, err);
        enqueueRequest("12951", "Senior Citizen Rao", 68, "Male", "9988776633", "2026-12-30", 2, reqId, err);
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
        if (t.totalSeats <= 0 || t.ticketPrice <= 0) { err = "Seats and fare must be positive numbers."; return false; }
        Train copy = t; copy.trainNumber = tn; copy.id = nextTrainId++; copy.availableSeats = copy.totalSeats;
        trains.push_back(copy); rebuildIndexes(); saveAll(); return true;
    }

    bool bookTicket(const std::string& trainNo, const std::string& name, int age,
                    const std::string& gender, const std::string& phone,
                    const std::string& date, Booking& out, std::string& err) {
        Train* t = findTrain(trainNo);
        if (!t) { err = "Train number '" + trim(trainNo) + "' not found."; return false; }
        if (trim(name).empty()) { err = "Passenger name is required."; return false; }
        if (age <= 0 || age > 120) { err = "Age must be between 1 and 120."; return false; }
        if (t->availableSeats <= 0) { err = "No seats available on " + t->trainName + "."; return false; }
        int seatIdx = (t->totalSeats - t->availableSeats) + 1;
        int coach = ((seatIdx - 1) / 60) + 1;
        int berth = ((seatIdx - 1) % 60) + 1;
        out = {genBookingId(), t->id, t->trainNumber, trim(name), age, gender, phone, trim(date),
               "S" + std::to_string(coach) + "-" + std::to_string(berth), t->ticketPrice, "CONFIRMED"};
        t->availableSeats--;
        listMgr.pushBooking(out); hashEngine.putBookingChain(out.bookingId, out);
        rebuildIndexes(); saveAll(); return true;
    }

    bool cancelBooking(const std::string& id, std::string& err) {
        std::string bid = trim(id);
        if (bid.empty()) { err = "Select a booking or enter a Booking ID."; return false; }
        Booking* b = listMgr.findBooking(bid);
        if (!b) { err = "Booking '" + bid + "' not found."; return false; }
        if (b->status == "CANCELLED") { err = "Booking is already cancelled."; return false; }
        b->status = "CANCELLED"; hashEngine.putBookingChain(b->bookingId, *b);
        if (Train* t = findTrainById(b->trainId)) t->availableSeats = std::min(t->totalSeats, t->availableSeats + 1);
        undoStack.push(b->bookingId); rebuildIndexes(); saveAll(); return true;
    }

    bool undoCancel(std::string& msg) {
        if (undoStack.empty()) { msg = "No cancellations to undo."; return false; }
        std::string id = undoStack.pop();
        Booking* b = listMgr.findBooking(id);
        if (!b) { msg = "Booking not found."; return false; }
        Train* t = findTrainById(b->trainId);
        if (!t || t->availableSeats <= 0) { msg = "No seats available to restore " + id + "."; return false; }
        b->status = "CONFIRMED"; t->availableSeats--; hashEngine.putBookingChain(b->bookingId, *b);
        rebuildIndexes(); saveAll(); msg = "Restored booking " + id + " to CONFIRMED."; return true;
    }

    bool enqueueRequest(const std::string& trainNo, const std::string& name, int age,
                        const std::string& gender, const std::string& phone,
                        const std::string& date, int prio, std::string& reqId, std::string& err) {
        Train* t = findTrain(trainNo);
        if (!t) { err = "Train number '" + trim(trainNo) + "' not found."; return false; }
        if (trim(name).empty()) { err = "Passenger name is required."; return false; }
        if (prio < 1 || prio > 3) { err = "Priority must be 1 (VIP), 2 (Senior), or 3 (Regular)."; return false; }
        WaitlistRequest r{genReqId(), t->id, t->trainNumber, trim(name), age, gender, phone, trim(date), prio};
        fifoQueue.enqueue(r); pq.push(r); reqId = r.requestId; saveAll(); return true;
    }

    bool processPriority(std::string& msg) {
        if (pq.empty()) { msg = "Priority waitlist is empty."; return false; }
        WaitlistRequest r = pq.pop();
        syncQueuesToFifo();
        Train* t = findTrainById(r.trainId);
        Booking b; std::string err;
        if (t && bookTicket(t->trainNumber, r.passengerName, r.age, r.gender, r.phone, r.journeyDate, b, err)) {
            msg = "Confirmed " + r.requestId + " (" + r.passengerName + ") -> " + b.bookingId + " | Seat " + b.seatNumber;
            return true;
        }
        msg = "Removed " + r.requestId + " (could not confirm: " + (t ? err : "train removed") + ")";
        saveAll();
        return false;
    }

    int trainCount() const { return static_cast<int>(trains.size()); }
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
    IDC_BTN_CLEAR = 112
};

static RailwayAppController* gCtrl = nullptr;
static HWND hTab = nullptr, hList = nullptr, hEditSearch = nullptr;
static HWND hBtnBook = nullptr, hBtnCancel = nullptr, hBtnUndo = nullptr;
static HWND hBtnAddTrain = nullptr, hBtnQueue = nullptr, hBtnProcess = nullptr;
static HWND hBtnSearch = nullptr, hBtnClear = nullptr;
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
                t.trainNumber.find(currentFilter) == std::string::npos &&
                t.trainName.find(currentFilter) == std::string::npos) continue;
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
                b.bookingId.find(currentFilter) == std::string::npos &&
                b.passengerName.find(currentFilter) == std::string::npos) continue;
            addRow(r++, {toW(b.bookingId), toW(b.trainNumber), toW(b.passengerName), toW(b.journeyDate),
                         toW(b.seatNumber), toW("Rs. " + std::to_string(static_cast<int>(b.fare))), toW(b.status)});
        }
    } else if (currentTab == 2) {
        setCols({L"Request ID", L"Train No", L"Priority", L"Passenger Name", L"Age", L"Date", L"Phone"},
                {150, 95, 115, 220, 65, 130, 145});
        int r = 0;
        for (const auto& q : gCtrl->getPriorityQueueSnapshot()) {
            std::string pLabel = q.priority == 1 ? "P1 - VIP" : (q.priority == 2 ? "P2 - Senior" : "P3 - Regular");
            addRow(r++, {toW(q.requestId), toW(q.trainNumber), toW(pLabel), toW(q.passengerName),
                         toW(std::to_string(q.age)), toW(q.journeyDate), toW(q.phone)});
        }
    } else {
        setCols({L"Departure", L"Train No", L"Train Name", L"Platform", L"Delay Status"},
                {115, 110, 300, 115, 130});
        int r = 0;
        for (const auto& d : gCtrl->getDepartures()) {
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
    std::wstring labels[4];
    std::wstring values[4];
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
        wchar_t buf[256]{};
        for (int i = 0; i < gDlgData->fieldCount; ++i) {
            GetDlgItemTextW(hDlg, 301 + i, buf, 256);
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
    dt->cx = 260;
    dt->cy = static_cast<short>(48 + d.fieldCount * 24);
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
        short y = static_cast<short>(12 + i * 24);
        addCtrl(static_cast<WORD>(201 + i), SS_LEFT, 12, y + 2, 92, 14, 0x0082, d.labels[i]);
        addCtrl(static_cast<WORD>(301 + i), WS_BORDER | WS_TABSTOP | ES_AUTOHSCROLL, 108, y, 138, 16, 0x0081, L"");
    }
    short btnY = static_cast<short>(18 + d.fieldCount * 24);
    addCtrl(IDOK, BS_DEFPUSHBUTTON | WS_TABSTOP, 132, btnY, 54, 18, 0x0080, L"Confirm");
    addCtrl(IDCANCEL, BS_PUSHBUTTON | WS_TABSTOP, 192, btnY, 54, 18, 0x0080, L"Cancel");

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

            hTab = CreateWindowExW(0, WC_TABCONTROLW, L"", WS_CHILD | WS_VISIBLE | WS_CLIPSIBLINGS,
                                   16, 134, 1068, 30, hwnd, (HMENU)IDC_TAB, nullptr, nullptr);
            SendMessageW(hTab, WM_SETFONT, (WPARAM)hFontBold, TRUE);
            const wchar_t* tabs[4] = {L"Trains (AVL Balanced)", L"Bookings Ledger", L"Priority Waitlist", L"Departures (Min-Heap)"};
            for (int i = 0; i < 4; ++i) {
                TCITEMW ti{}; ti.mask = TCIF_TEXT; ti.pszText = const_cast<LPWSTR>(tabs[i]);
                TabCtrl_InsertItem(hTab, i, &ti);
            }

            hList = CreateWindowExW(WS_EX_CLIENTEDGE, WC_LISTVIEWW, L"",
                                    WS_CHILD | WS_VISIBLE | LVS_REPORT | LVS_SINGLESEL | LVS_SHOWSELALWAYS,
                                    16, 168, 1068, 388, hwnd, (HMENU)IDC_LIST, nullptr, nullptr);
            SendMessageW(hList, WM_SETFONT, (WPARAM)hFontUI, TRUE);
            ListView_SetExtendedListViewStyle(hList, LVS_EX_FULLROWSELECT | LVS_EX_GRIDLINES | LVS_EX_DOUBLEBUFFER);

            int y = 570;
            hBtnBook = CreateWindowExW(0, L"BUTTON", L"Book Ticket", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 16, y, 112, 34, hwnd, (HMENU)IDC_BTN_BOOK, nullptr, nullptr);
            hBtnCancel = CreateWindowExW(0, L"BUTTON", L"Cancel Booking", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 136, y, 122, 34, hwnd, (HMENU)IDC_BTN_CANCEL, nullptr, nullptr);
            hBtnUndo = CreateWindowExW(0, L"BUTTON", L"Undo Cancel", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 266, y, 112, 34, hwnd, (HMENU)IDC_BTN_UNDO, nullptr, nullptr);
            hBtnAddTrain = CreateWindowExW(0, L"BUTTON", L"Add Train", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 386, y, 100, 34, hwnd, (HMENU)IDC_BTN_ADD_TRAIN, nullptr, nullptr);
            hBtnQueue = CreateWindowExW(0, L"BUTTON", L"Add Waitlist", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 494, y, 112, 34, hwnd, (HMENU)IDC_BTN_QUEUE, nullptr, nullptr);
            hBtnProcess = CreateWindowExW(0, L"BUTTON", L"Dispatch Next", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 614, y, 116, 34, hwnd, (HMENU)IDC_BTN_PROCESS, nullptr, nullptr);

            hEditSearch = CreateWindowExW(WS_EX_CLIENTEDGE, L"EDIT", L"", WS_CHILD | WS_VISIBLE | ES_AUTOHSCROLL, 746, y + 3, 180, 28, hwnd, (HMENU)IDC_EDIT_SEARCH, nullptr, nullptr);
            hBtnSearch = CreateWindowExW(0, L"BUTTON", L"Search", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 934, y + 2, 72, 30, hwnd, (HMENU)IDC_BTN_SEARCH, nullptr, nullptr);
            hBtnClear = CreateWindowExW(0, L"BUTTON", L"Clear", WS_CHILD | WS_VISIBLE | BS_PUSHBUTTON, 1012, y + 2, 72, 30, hwnd, (HMENU)IDC_BTN_CLEAR, nullptr, nullptr);

            HWND btns[] = {hBtnBook, hBtnCancel, hBtnUndo, hBtnAddTrain, hBtnQueue, hBtnProcess, hBtnSearch, hBtnClear};
            for (HWND b : btns) SendMessageW(b, WM_SETFONT, (WPARAM)hFontBold, TRUE);
            SendMessageW(hEditSearch, WM_SETFONT, (WPARAM)hFontUI, TRUE);

            refreshView(hwnd);
            return 0;
        }
        case WM_PAINT: {
            PAINTSTRUCT ps;
            HDC hdc = BeginPaint(hwnd, &ps);
            RECT rc; GetClientRect(hwnd, &rc);
            FillRect(hdc, &rc, hBrushBg);

            RECT hdr = {0, 0, rc.right, 52};
            FillRect(hdc, &hdr, hBrushHeader);
            SetBkMode(hdc, TRANSPARENT);
            SetTextColor(hdc, RGB(255, 255, 255));
            SelectObject(hdc, hFontTitle);
            RECT tRect = {18, 0, rc.right - 20, 52};
            DrawTextW(hdc, L"RailOps  —  Railway Management & Dispatch", -1, &tRect, DT_LEFT | DT_SINGLELINE | DT_VCENTER);

            if (gCtrl) {
                drawCard(hdc, {16, 64, 272, 122}, L"ACTIVE TRAINS", toW(std::to_string(gCtrl->trainCount())), RGB(37, 99, 235));
                drawCard(hdc, {284, 64, 540, 122}, L"AVAILABLE SEATS",
                         toW(std::to_string(gCtrl->availableSeatsTotal()) + " / " + std::to_string(gCtrl->totalSeatsTotal())), RGB(16, 185, 129));
                drawCard(hdc, {552, 64, 808, 122}, L"CONFIRMED REVENUE",
                         toW("Rs. " + std::to_string(static_cast<int>(gCtrl->revenueTotal()))), RGB(245, 158, 11));
                drawCard(hdc, {820, 64, 1084, 122}, L"WAITLIST  |  UNDO STACK",
                         toW(std::to_string(gCtrl->queueSize()) + "  |  " + std::to_string(gCtrl->undoSize())), RGB(139, 92, 246));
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
            if (id == IDC_BTN_BOOK) {
                std::string tn = (currentTab == 0) ? selectedFirstCol() : "12723";
                if (tn.empty()) tn = "12723";
                InputDialogData d;
                d.title = L"Book Ticket"; d.fieldCount = 4;
                d.labels[0] = L"Train Number"; d.values[0] = toW(tn);
                d.labels[1] = L"Passenger Name"; d.values[1] = L"";
                d.labels[2] = L"Age"; d.values[2] = L"28";
                d.labels[3] = L"Date (YYYY-MM-DD)"; d.values[3] = L"2026-12-28";
                if (showDialog(hwnd, d)) {
                    int age = 0;
                    if (!parseInt(toA(d.values[2]), age)) {
                        MessageBoxW(hwnd, L"Please enter a valid numeric age.", L"Validation Error", MB_ICONWARNING);
                        return 0;
                    }
                    Booking b; std::string err;
                    if (gCtrl->bookTicket(toA(d.values[0]), toA(d.values[1]), age, "Other", "9000000000", toA(d.values[3]), b, err)) {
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
                        MessageBoxW(hwnd, L"Booking cancelled and seat released back to inventory.", L"Cancelled", MB_ICONINFORMATION);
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
                d.title = L"Add New Train"; d.fieldCount = 4;
                d.labels[0] = L"Train Number"; d.values[0] = L"";
                d.labels[1] = L"Train Name"; d.values[1] = L"";
                d.labels[2] = L"Total Seats"; d.values[2] = L"120";
                d.labels[3] = L"Fare (INR)"; d.values[3] = L"1500";
                if (showDialog(hwnd, d)) {
                    int seats = 0; double fare = 0.0;
                    if (!parseInt(toA(d.values[2]), seats) || !parseDouble(toA(d.values[3]), fare)) {
                        MessageBoxW(hwnd, L"Seats and Fare must be valid numbers.", L"Validation Error", MB_ICONWARNING);
                        return 0;
                    }
                    Train t{0, toA(d.values[0]), toA(d.values[1]), "Hyderabad Deccan", "Chennai Central", "18:00", "06:30", seats, seats, fare, "ACTIVE"};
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
                d.title = L"Add Priority Waitlist Request"; d.fieldCount = 4;
                d.labels[0] = L"Train Number"; d.values[0] = toW(tn);
                d.labels[1] = L"Passenger Name"; d.values[1] = L"";
                d.labels[2] = L"Age"; d.values[2] = L"65";
                d.labels[3] = L"Priority (1=VIP,2=Sr,3=Reg)"; d.values[3] = L"1";
                if (showDialog(hwnd, d)) {
                    int age = 0, prio = 3;
                    if (!parseInt(toA(d.values[2]), age) || !parseInt(toA(d.values[3]), prio)) {
                        MessageBoxW(hwnd, L"Age and Priority must be valid numbers.", L"Validation Error", MB_ICONWARNING);
                        return 0;
                    }
                    std::string reqId, err;
                    if (gCtrl->enqueueRequest(toA(d.values[0]), toA(d.values[1]), age, "Other", "9000000000", "2026-12-30", prio, reqId, err)) {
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
                                WS_OVERLAPPED | WS_CAPTION | WS_SYSMENU | WS_MINIMIZEBOX,
                                CW_USEDEFAULT, CW_USEDEFAULT, 1116, 660,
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
