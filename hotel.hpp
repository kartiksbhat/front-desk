// hotel.hpp: what Front Desk can do. hotel.cpp holds the hotel's code, menu.cpp the menu, main.cpp starts
// the program and check.cpp tests it. The guide explains every TODO step by step.
#pragma once

#include <iosfwd>
#include <optional>
#include <string>
#include <utility>
#include <vector>

// A room. Its details are set once, when it is made, and never change: they are private, and the getters
// hand them out read-only.
class Room {
public:
    Room(int number, std::string type, int rate) : number_(number), type_(std::move(type)), rate_(rate) {}
    int number() const { return number_; }
    const std::string& type() const { return type_; }
    int rate() const { return rate_; }               // rupees a night

private:
    int number_;
    std::string type_;
    int rate_;
};

// A guest, made the same way.
class Guest {
public:
    Guest(std::string id, std::string name, std::string phone)
        : id_(std::move(id)), name_(std::move(name)), phone_(std::move(phone)) {}
    const std::string& id() const { return id_; }    // G007
    const std::string& name() const { return name_; }
    const std::string& phone() const { return phone_; }

private:
    std::string id_;
    std::string name_;
    std::string phone_;
};

// One stay in one room. A struct, not a class: plain data that Hotel looks after.
struct Booking {
    std::string id;              // B0042
    int room = 0;
    std::string guest;           // the guest's id, such as G007
    std::string check_in;        // YYYY-MM-DD: the first night
    std::string check_out;       // YYYY-MM-DD: the morning the guest leaves
    bool checked_out = false;    // true once the guest has left
};

// The answer to a request: ok and the result (a booking number, a bill), or why not.
struct Outcome {
    bool ok = false;
    std::string text;
};

// Done: text without the spaces, tabs and \r at either end.
std::string trim(const std::string& text);

// Done: text in small letters.
std::string lower(std::string text);

// Done: the fields of one line of a .csv file, trimmed: "101,Single,1800" gives 101, Single and 1800.
std::vector<std::string> split_csv(const std::string& line);

// Done: the whole number in text, or std::nullopt: "1800" gives 1800, "18OO" and "" give nothing.
std::optional<int> whole_number(const std::string& text);

// Done: true when text is a real date written YYYY-MM-DD. 2026-02-29 is not: 2026 is not a leap year.
bool is_date(const std::string& text);

// Done: the nights from check_in to check_out, both real dates: 2026-12-30 to 2027-01-02 is 3.
int nights(const std::string& check_in, const std::string& check_out);

// Done: ids. id_number("B0042") is 42; make_id('B', 43, 4) is "B0043".
int id_number(const std::string& id);
std::string make_id(char letter, int number, int digits);

// TODO 1: true when a stay from in1 to out1 and a stay from in2 to out2 need the room on the same night.
bool dates_clash(const std::string& in1, const std::string& out1, const std::string& in2,
                 const std::string& out2);

class Hotel {
public:
    // TODO 2: read rooms.csv, guests.csv and bookings.csv. where starts every file name: "data/" reads
    // data/rooms.csv. Returns "" when all is well, or what is wrong and where.
    std::string load(const std::string& where);

    // TODO 3: write guests.csv and bookings.csv (the rooms never change). Returns "" or what went wrong.
    std::string save(const std::string& where) const;

    // TODO 4: book a room for a guest from check_in to check_out. ok: the new booking's number.
    Outcome book(int room_number, const std::string& guest_id, const std::string& check_in,
                 const std::string& check_out);

    // TODO 5: check a booking out. ok: the bill, "3 nights in room 204 at Rs 2600: Rs 7800".
    Outcome check_out(const std::string& booking_id);

    // TODO 6: the bookings whose number is text, or whose guest's name or phone contains it (any case).
    std::vector<Booking> find(const std::string& text) const;

    // Done: the rooms free for every night from check_in to check_out.
    std::vector<Room> free_rooms(const std::string& check_in, const std::string& check_out) const;

    // Done: add a guest and return the new guest's id.
    std::string add_guest(const std::string& name, const std::string& phone);

    // Done: look things up; nullptr when there is no such room or guest.
    const Room* room(int number) const;
    const Guest* guest(const std::string& id) const;
    const std::vector<Room>& rooms() const { return rooms_; }
    const std::vector<Guest>& guests() const { return guests_; }
    const std::vector<Booking>& bookings() const { return bookings_; }

private:
    std::vector<Room> rooms_;
    std::vector<Guest> guests_;
    std::vector<Booking> bookings_;
};

// Done (menu.cpp): the menu. Loads the files that start with where, and saves them on Exit.
int run(std::istream& in, std::ostream& out, const std::string& where);
