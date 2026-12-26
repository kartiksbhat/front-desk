# Front Desk

A hotel front desk for the command line, in C++: Room and Guest classes, bookings saved in CSV files with fstream, free-room search, check-out with a bill, and no double bookings.

**Built for:** Workora C++ Programming, Task 3 (Hotel Management System)

![The program running in a terminal](screenshot.png)

## What it does

- Room and Guest classes that keep their details private behind getters
- Loads 40 rooms, 60 guests and 389 bookings from CSV files, and names the file and line of any bad data
- Books a room only when it is free for every night: a double booking is refused, naming the booking in the way
- Checks guests out with a bill, and finds bookings by number, guest name or phone
- Saves guests and bookings with fstream, so nothing is lost when the program ends

## Build and run it

You need a C++17 compiler: g++ 9 or newer, clang 10 or newer, or Visual Studio 2019 or newer.

1. Build it: `g++ -std=c++17 -Wall -o front-desk main.cpp hotel.cpp menu.cpp`
2. Run it from the starter folder, the one that holds data/: `./front-desk`.
3. Choose from the menu. 0 saves the guests and bookings back to data/ and exits.

## How I checked it

- `g++ -std=c++17 -Wall -o check check.cpp hotel.cpp menu.cpp`, then `./check`, runs the checks that came with the task (20 of 20 passed with no warnings).
- Built and ran `front-desk` by hand: tested invalid menu choices and non-numeric room input (`G108`), added guest `G061`, booked room `101` for 10 nights (`B0390`), and confirmed the changes saved to `data/` on exit.

## What this project taught me

I learned how to structure a C++ program around classes with private data behind getters, validate CSV files with clear line-by-line error reporting, and persist updates using `std::ifstream` and `std::ofstream`. The trickiest part was handling date-overlap logic cleanly without blocking back-to-back stays and keeping all validation order and error messages consistent. Next, I would add a cancel-booking option and support editing guest details directly from the menu.