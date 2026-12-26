// menu.cpp: Front Desk's menu, written for you. It only talks to the person at the desk: every decision
// is made by Hotel, in hotel.cpp. Read it to see how your functions are used.
#include <algorithm>
#include <cctype>
#include <iomanip>
#include <iostream>

#include "hotel.hpp"

namespace {

const char* const kMenu =
    "\n"
    "  1  Free rooms for some dates\n"
    "  2  Book a room\n"
    "  3  Check a guest out\n"
    "  4  Find bookings by number, guest name or phone\n"
    "  5  Add a guest\n"
    "  0  Save and exit\n";

// One answer from the person at the desk, or std::nullopt when the typing has ended.
std::optional<std::string> ask(std::istream& in, std::ostream& out, const std::string& prompt) {
    out << prompt;
    std::string line;
    if (!std::getline(in, line)) return std::nullopt;
    return trim(line);
}

std::string upper(std::string text) {
    for (char& c : text) c = static_cast<char>(std::toupper(static_cast<unsigned char>(c)));
    return text;
}

// 1: the free rooms for a stay, one line for each type of room. false when the typing ended.
bool show_free_rooms(std::istream& in, std::ostream& out, const Hotel& hotel) {
    std::optional<std::string> check_in = ask(in, out, "Check-in (YYYY-MM-DD):  ");
    if (!check_in) return false;
    std::optional<std::string> check_out = ask(in, out, "Check-out (YYYY-MM-DD): ");
    if (!check_out) return false;
    if (!is_date(*check_in) || !is_date(*check_out) || nights(*check_in, *check_out) < 1) {
        out << "Write two dates as YYYY-MM-DD, check-out after check-in.\n";
        return true;
    }
    std::vector<Room> free = hotel.free_rooms(*check_in, *check_out);
    out << "Free for " << nights(*check_in, *check_out) << " nights: " << free.size() << " rooms\n";
    std::vector<std::string> types;
    for (const Room& r : hotel.rooms())
        if (std::find(types.begin(), types.end(), r.type()) == types.end()) types.push_back(r.type());
    for (const std::string& type : types) {
        out << "  " << std::left << std::setw(7) << type;
        int count = 0;
        for (const Room& r : free) {
            if (r.type() != type) continue;
            if (count++ == 0) out << " Rs " << std::setw(5) << r.rate();
            out << ' ' << r.number();
        }
        out << (count ? "\n" : " none free\n");
    }
    return true;
}

// 2: book a room. false when the typing ended.
bool book_room(std::istream& in, std::ostream& out, Hotel& hotel) {
    std::optional<std::string> room = ask(in, out, "Room number: ");
    if (!room) return false;
    std::optional<std::string> guest = ask(in, out, "Guest id (such as G007): ");
    if (!guest) return false;
    std::optional<std::string> check_in = ask(in, out, "Check-in (YYYY-MM-DD):  ");
    if (!check_in) return false;
    std::optional<std::string> check_out = ask(in, out, "Check-out (YYYY-MM-DD): ");
    if (!check_out) return false;
    std::optional<int> number = whole_number(*room);
    if (!number) {
        out << "Not booked: " << *room << " is not a room number.\n";
        return true;
    }
    Outcome done = hotel.book(*number, upper(*guest), *check_in, *check_out);
    if (!done.ok) {
        out << "Not booked: " << done.text << "\n";
        return true;
    }
    int n = nights(*check_in, *check_out);
    out << "Booked " << done.text << ": room " << *number << " for " << hotel.guest(upper(*guest))->name()
        << ", " << n << (n == 1 ? " night.\n" : " nights.\n");
    return true;
}

// 4: the bookings that match what is typed, one line each.
bool find_bookings(std::istream& in, std::ostream& out, const Hotel& hotel) {
    std::optional<std::string> text = ask(in, out, "Booking number, name or phone: ");
    if (!text) return false;
    std::vector<Booking> found = hotel.find(*text);
    for (const Booking& b : found) {
        const Guest* g = hotel.guest(b.guest);
        out << "  " << b.id << "  room " << b.room << "  " << std::left << std::setw(18)
            << (g ? g->name() : b.guest) << b.check_in << " to " << b.check_out
            << (b.checked_out ? "  checked out\n" : "\n");
    }
    out << found.size() << (found.size() == 1 ? " booking found.\n" : " bookings found.\n");
    return true;
}

// 5: add a guest.
bool add_guest(std::istream& in, std::ostream& out, Hotel& hotel) {
    std::optional<std::string> name = ask(in, out, "Name: ");
    if (!name) return false;
    std::optional<std::string> phone = ask(in, out, "Phone (10 digits): ");
    if (!phone) return false;
    if (name->empty() || name->find(',') != std::string::npos) {
        out << "Not added: type a name, without commas.\n";
    } else if (phone->size() != 10 || phone->find_first_not_of("0123456789") != std::string::npos) {
        out << "Not added: a phone number is 10 digits.\n";
    } else {
        out << "Added " << hotel.add_guest(*name, *phone) << ": " << *name << ".\n";
    }
    return true;
}

}  // namespace

int run(std::istream& in, std::ostream& out, const std::string& where) {
    Hotel hotel;
    std::string problem = hotel.load(where);
    if (!problem.empty()) {
        out << "Front Desk cannot start: " << problem << "\n";
        return 1;
    }
    out << "Front Desk: " << hotel.rooms().size() << " rooms, " << hotel.guests().size() << " guests and "
        << hotel.bookings().size() << " bookings, from " << where << "\n" << kMenu;
    for (bool going = true; going;) {
        std::optional<std::string> choice = ask(in, out, "\nChoose 0-5: ");
        if (!choice || *choice == "0") break;
        if (*choice == "1") {
            going = show_free_rooms(in, out, hotel);
        } else if (*choice == "2") {
            going = book_room(in, out, hotel);
        } else if (*choice == "3") {
            std::optional<std::string> id = ask(in, out, "Booking number: ");
            if (!id) break;
            Outcome done = hotel.check_out(*id);
            out << (done.ok ? "Checked out. " : "") << done.text << "\n";
        } else if (*choice == "4") {
            going = find_bookings(in, out, hotel);
        } else if (*choice == "5") {
            going = add_guest(in, out, hotel);
        } else {
            out << "Choose a number from 0 to 5." << kMenu;
        }
    }
    problem = hotel.save(where);
    if (!problem.empty()) {
        out << "\nNot saved: " << problem << "\n";
        return 1;
    }
    out << "\nSaved to " << where << ". Goodbye.\n";
    return 0;
}
