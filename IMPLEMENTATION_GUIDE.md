# RailOps v3 — Implementation Guide

## Functional operations in this build
- Train directory and train registration with duplicate-number validation.
- Passenger ticket booking with generated booking ID/PNR and seat allocation.
- Booking cancellation and seat release.
- Undo most recent cancellation using a stack.
- Waitlist registration with VIP / Senior / Regular priority.
- Waitlist dispatch chooses the highest-priority eligible request and retains requests that cannot yet be confirmed.
- Cancellation workflow attempts one waitlist promotion immediately after releasing a seat.
- PNR / ticket enquiry.
- Seat availability display.
- Train operating status updates.
- Departure ordering using a min-heap.
- Local CSV persistence across restarts.
- Append-only audit log for important operations.
- Exportable operations report.

## Data files
The application creates `data/` beside the executable/current working directory:
- `trains.csv`
- `bookings.csv`
- `queue.csv`
- `counters.txt`
- `audit.log`
- `operations_report.txt` (created when Export Reports is selected)

Keep the entire `data` folder to retain records. Do not run multiple copies against the same data folder at the same time.

## Build
Run `build_and_run.bat`, or compile manually:

```powershell
g++ -std=c++17 -O2 -Wall -Wextra app.cpp -mwindows -municode -lcomctl32 -luser32 -lgdi32 -lshell32 -o RailOpsApp.exe
```

Then:

```powershell
.\RailOpsApp.exe
```

## Important scope
This is a local educational simulation, not an IRCTC/Indian Railways integration. It has no live train feed, real payments, identity verification, production authentication, signalling integration, or live platform coordination. RAC, coach/class-specific inventory and fare rules, and production-grade role permissions are not implemented in this build. The sample platform values and train status are demonstration data.
