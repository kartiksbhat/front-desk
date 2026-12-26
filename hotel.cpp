
#include "hotel.hpp"

#include <algorithm>
#include <cctype>
#include <fstream>
#include <stdexcept>


std::string trim(const std::string& text) {
    std::size_t first = text.find_first_not_of(" \t\r");
    if (first == std::string::npos) return "";
    std::size_t last = text.find_last_not_of(" \t\r");
    return text.substr(first, last - first + 1);
}

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

std::vector<std::string> split_csv(const std::string& line) {
    std::vector<std::string> fields;
    std::size_t start = 0;
    for (;;) {
        std::size_t comma = line.find(',', start);
        fields.push_back(trim(line.substr(start, comma - start)));
        if (comma == std::string::npos) return fields;
        start = comma + 1;
    }
}

std::optional<int> whole_number(const std::string& text) {
    std::string t = trim(text);
    bool digits = !t.empty() && t.find_first_not_of("0123456789") == std::string::npos;
    if (!digits || t.size() > 9) return std::nullopt;            
    return std::stoi(t);
}

static int days_in_month(int year, int month) {
    static const int days[] = {31, 28, 31, 30, 31, 30, 31, 31, 30, 31, 30, 31};
    bool leap = (year % 4 == 0 && year % 100 != 0) || year % 400 == 0;
    return month == 2 && leap ? 29 : days[month - 1];
}

bool is_date(const std::string& text) {
    if (text.size() != 10 || text[4] != '-' || text[7] != '-') return false;
    for (int i : {0, 1, 2, 3, 5, 6, 8, 9})
        if (!std::isdigit(static_cast<unsigned char>(text[i]))) return false;
    int year = std::stoi(text.substr(0, 4)), month = std::stoi(text.substr(5, 2));
    int day = std::stoi(text.substr(8));
    return year >= 1900 && month >= 1 && month <= 12 && day >= 1 && day <= days_in_month(year, month);
}


static long day_number(const std::string& date) {
    long year = std::stoi(date.substr(0, 4)), month = std::stoi(date.substr(5, 2));
    long day = std::stoi(date.substr(8));
    if (month <= 2) year -= 1;
    long era = year / 400, year_of_era = year - era * 400;
    long day_of_year = (153 * (month > 2 ? month - 3 : month + 9) + 2) / 5 + day - 1;
    return era * 146097 + year_of_era * 365 + year_of_era / 4 - year_of_era / 100 + day_of_year;
}

int nights(const std::string& check_in, const std::string& check_out) {
    return static_cast<int>(day_number(check_out) - day_number(check_in));
}

int id_number(const std::string& id) {
    if (id.size() < 2) return 0;
    return whole_number(id.substr(1)).value_or(0);
}

std::string make_id(char letter, int number, int digits) {
    std::string n = std::to_string(number);
    while (static_cast<int>(n.size()) < digits) n.insert(0, "0");
    return letter + n;
}




bool dates_clash(const std::string& in1, const std::string& out1, const std::string& in2,
                 const std::string& out2) {
    return in1 < out2 && in2 < out1;
}


std::string Hotel::load(const std::string& where) {
    rooms_.clear();
    guests_.clear();
    bookings_.clear();

    std::string line, name = where + "rooms.csv";
    std::ifstream rooms(name);
    if (!rooms) return "Cannot open " + name;
    std::getline(rooms, line);                                        
    for (int n = 2; std::getline(rooms, line); ++n) {
        if (trim(line).empty()) continue;
        std::vector<std::string> f = split_csv(line);
        std::string at = name + " line " + std::to_string(n) + ": ";
        if (f.size() != 3) return at + "expected 3 fields, found " + std::to_string(f.size());
        std::optional<int> number = whole_number(f[0]), rate = whole_number(f[2]);
        if (!number) return at + f[0] + " is not a room number";
        if (!rate) return at + f[2] + " is not a rate";
        rooms_.emplace_back(*number, f[1], *rate);
    }

    name = where + "guests.csv";
    std::ifstream guests(name);
    if (!guests) return "Cannot open " + name;
    std::getline(guests, line);                                       
    for (int n = 2; std::getline(guests, line); ++n) {
        if (trim(line).empty()) continue;
        std::vector<std::string> f = split_csv(line);
        std::string at = name + " line " + std::to_string(n) + ": ";
        if (f.size() != 3) return at + "expected 3 fields, found " + std::to_string(f.size());
        guests_.emplace_back(f[0], f[1], f[2]);
    }

    name = where + "bookings.csv";
    std::ifstream bookings(name);
    if (!bookings) return "Cannot open " + name;
    std::getline(bookings, line);                                     
    for (int n = 2; std::getline(bookings, line); ++n) {
        if (trim(line).empty()) continue;
        std::vector<std::string> f = split_csv(line);
        std::string at = name + " line " + std::to_string(n) + ": ";
        if (f.size() != 6) return at + "expected 6 fields, found " + std::to_string(f.size());
        std::optional<int> room_num = whole_number(f[1]);
        if (!room_num || !room(*room_num)) return at + "there is no room " + f[1];
        if (!guest(f[2])) return at + "there is no guest " + f[2];
        if (!is_date(f[3])) return at + f[3] + " is not a date";
        if (!is_date(f[4])) return at + f[4] + " is not a date";
        if (f[5] != "booked" && f[5] != "checked-out")
            return at + f[5] + " is not a valid status";
        bookings_.push_back(Booking{f[0], *room_num, f[2], f[3], f[4], f[5] == "checked-out"});
    }

    return "";
}

std::string Hotel::save(const std::string& where) const {
    std::string name = where + "guests.csv";
    std::ofstream guests(name);
    if (!guests) return "Cannot write " + name;
    guests << "id,name,phone\n";
    for (const Guest& g : guests_) {
        guests << g.id() << ',' << g.name() << ',' << g.phone() << '\n';
    }
    if (!guests) return "Cannot write " + name;

    name = where + "bookings.csv";
    std::ofstream bookings(name);
    if (!bookings) return "Cannot write " + name;
    bookings << "id,room,guest,check_in,check_out,status\n";
    for (const Booking& b : bookings_) {
        bookings << b.id << ',' << b.room << ',' << b.guest << ',' << b.check_in << ','
                 << b.check_out << ',' << (b.checked_out ? "checked-out" : "booked") << '\n';
    }
    if (!bookings) return "Cannot write " + name;

    return "";
}


Outcome Hotel::book(int room_number, const std::string& guest_id, const std::string& check_in,
                    const std::string& check_out) {
    if (!room(room_number)) {
        return {false, "There is no room " + std::to_string(room_number) + "."};
    }
    if (!guest(guest_id)) {
        return {false, "There is no guest " + guest_id + "."};
    }
    if (!is_date(check_in)) {
        return {false, check_in + " is not a date: write it as YYYY-MM-DD."};
    }
    if (!is_date(check_out)) {
        return {false, check_out + " is not a date: write it as YYYY-MM-DD."};
    }
    if (check_out <= check_in) {
        return {false, "Check-out must be after check-in."};
    }
    for (const Booking& b : bookings_) {
        if (b.room == room_number && !b.checked_out &&
            dates_clash(check_in, check_out, b.check_in, b.check_out)) {
            return {false, "Room " + std::to_string(room_number) + " is booked from " + b.check_in +
                               " to " + b.check_out + " (" + b.id + ")."};
        }
    }

    int highest = 0;
    for (const Booking& b : bookings_) highest = std::max(highest, id_number(b.id));
    std::string id = make_id('B', highest + 1, 4);
    bookings_.push_back(Booking{id, room_number, guest_id, check_in, check_out, false});
    return {true, id};
}


Outcome Hotel::check_out(const std::string& booking_id) {
    std::string target = lower(trim(booking_id));
    for (Booking& b : bookings_) {
        if (lower(b.id) == target) {
            if (b.checked_out) {
                return {false, b.id + " is already checked out."};
            }
            b.checked_out = true;
            int n = nights(b.check_in, b.check_out);
            const Room* r = room(b.room);
            int rate = r ? r->rate() : 0;
            int total = n * rate;
            std::string bill = std::to_string(n) + (n == 1 ? " night" : " nights") +
                               " in room " + std::to_string(b.room) + " at Rs " +
                               std::to_string(rate) + ": Rs " + std::to_string(total);
            return {true, bill};
        }
    }
    return {false, "There is no booking " + booking_id + "."};
}


std::vector<Booking> Hotel::find(const std::string& text) const {
    std::vector<Booking> found;
    std::string query = lower(trim(text));
    if (query.empty()) return found;

    bool check_phone = query.size() >= 4 &&
                       query.find_first_not_of("0123456789") == std::string::npos;

    for (const Booking& b : bookings_) {
        if (lower(b.id) == query) {
            found.push_back(b);
            continue;
        }
        const Guest* g = guest(b.guest);
        if (!g) continue;
        if (lower(g->name()).find(query) != std::string::npos ||
            (check_phone && g->phone().find(query) != std::string::npos)) {
            found.push_back(b);
        }
    }
    return found;
}


std::vector<Room> Hotel::free_rooms(const std::string& check_in, const std::string& check_out) const {
    std::vector<Room> free;
    for (const Room& r : rooms_) {
        bool taken = false;
        for (const Booking& b : bookings_) {
            bool in_use = b.room == r.number() && !b.checked_out;
            if (in_use && dates_clash(check_in, check_out, b.check_in, b.check_out)) taken = true;
        }
        if (!taken) free.push_back(r);
    }
    return free;
}

std::string Hotel::add_guest(const std::string& name, const std::string& phone) {
    int highest = 0;
    for (const Guest& g : guests_) highest = std::max(highest, id_number(g.id()));
    std::string id = make_id('G', highest + 1, 3);
    guests_.emplace_back(id, name, phone);
    return id;
}

const Room* Hotel::room(int number) const {
    for (const Room& r : rooms_)
        if (r.number() == number) return &r;
    return nullptr;
}

const Guest* Hotel::guest(const std::string& id) const {
    for (const Guest& g : guests_)
        if (g.id() == id) return &g;
    return nullptr;
}