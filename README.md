# RailOps — Railway Reservation & Operations System (C++17)

A native Windows desktop academic simulation built with C++17 and the Win32 API. Core operations, data structures, validation, seat inventory, and local persistence are implemented in C++.

## Interactive railway operations

- Train directory with route, schedule, fare, seat inventory, and operating status.
- Register a train with validation and duplicate train-number checks.
- Book a passenger ticket and allocate the first genuinely free seat.
- Cancel a booking and return its seat to inventory.
- Undo the most recent cancellation using a stack.
- Add passengers to the priority waitlist (VIP, Senior, Regular).
- Dispatch the highest-priority eligible waitlist request when a seat is available.
- Remove a waitlist request by request ID.
- PNR / ticket enquiry by booking ID.
- Seat availability view for a selected train.
- Update train operating status (ACTIVE, DELAYED, CANCELLED).
- Search the current train, booking, waitlist, or departure view.
- Departure board generated from the departure min-heap.
- CSV persistence for trains, bookings, waitlist requests, and ID counters.
- Append-only audit log for bookings, cancellations, undo, waitlist and train-status actions.
- Exportable operations report with inventory, booking, waitlist and revenue summaries.
- Cancellation releases the seat and the UI immediately attempts to promote the next eligible waitlist request.

## C++ concepts / data structures

- AVL tree for sorted train directory.
- Hash tables for train and booking lookup.
- Singly, doubly, and circular linked-list structures.
- Stack for cancellation undo.
- Queue and priority queue for waitlist operations.
- Min-heap for departure ordering.
- File handling for local CSV persistence.
- Win32 API controls for the interactive Windows desktop interface.

## Requirements

- Windows 10/11, 64-bit
- MSYS2 UCRT64 MinGW-w64 GCC
- VS Code (recommended)

## Run from VS Code PowerShell

Open the folder containing `app.cpp` in VS Code. In the terminal, run:

```powershell
g++ --version
```

Compile:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra app.cpp -mwindows -municode -lcomctl32 -luser32 -lgdi32 -lshell32 -o RailOpsApp.exe
```

Launch:

```powershell
.\RailOpsApp.exe
```

Or build and launch with:

```powershell
.\build_and_run.bat
```

In VS Code, press `Ctrl+Shift+B` and select **Build RailOps** to compile using the included task.

## Data files

The application creates a `data` folder in the current working directory containing `trains.csv`, `bookings.csv`, `queue.csv`, `counters.txt`, and `audit.log`. The **Export Reports** action writes `operations_report.txt` and opens it in the default text editor. Keep this folder to retain records between runs. Back it up before manually editing or deleting records. Run only one instance against a given data folder at a time.

## Suggested faculty demonstration

1. Open Train Directory and select a train.
2. Book a passenger and note the generated PNR and seat number.
3. Open PNR / Ticket Details and retrieve the ticket.
4. Open Seat Availability and verify that the allocated seat is marked BOOKED.
5. Cancel the booking and verify seat inventory is restored.
6. Use Undo Cancel to restore the ticket.
7. Add a waitlist passenger, then use Dispatch Next to confirm an eligible request.
8. Remove a pending waitlist request and update a train status.
9. Use **Export Reports** to generate the operations summary and inspect `data/audit.log`.
10. Close and reopen the app to demonstrate CSV persistence.

## Scope and limitations

This is a local academic railway reservation and operations simulation. It is not connected to IRCTC or Indian Railways, live train-running feeds, signalling systems, real payment gateways, or production reservation inventory. Train status and platform details are demonstration data, not live operational information. It does not implement real-world RAC rules, coach/class-specific fare inventory, real identity verification, user authentication, or live platform-conflict coordination; these would require a separate, carefully tested implementation.
