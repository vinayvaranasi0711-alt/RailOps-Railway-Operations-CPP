# Project Changelog — Interactive Railway Edition

This edition extends the dashboard with operational actions instead of read-only views.

- Added PNR / ticket enquiry.
- Added seat availability display based on confirmed bookings.
- Added train status administration (ACTIVE / DELAYED / CANCELLED).
- Added waitlist request removal.
- Kept ticket booking, seat allocation, cancellation, cancellation undo, waitlist registration, priority dispatch, train registration, search, and departure ordering.
- Expanded the action area into two rows for clearer access to reservation and operations tools.
- Updated the application identity to emphasize passenger reservation and railway control.
- Preserved the uploaded source separately as `app_original.cpp`.

All records are local CSV data. This is a simulation and does not connect to live railway infrastructure.

- Added append-only `data/audit.log` for important operational actions.
- Added **Export Reports** action to generate and open `data/operations_report.txt`.
- Updated build configuration to link Windows Shell API (`-lshell32`) for opening the report.
