// check.cpp: checks your code the way a reviewer would.
//
// Build it and run it in this folder (on Windows, type .\check instead of ./check):
//
//     g++ -std=c++17 -Wall -o check check.cpp hotel.cpp menu.cpp
//     ./check
//
// Each line says PASS or FAIL, and a FAIL line says what came back instead. Build check again after every
// change: it holds a copy of your code from the moment it was built. The checks type into your functions
// and read what they print, and checks that save files use temporary files, so your own files stay as they
// are. You do not need to change this file.

#include <algorithm>
#include <cctype>
#include <cmath>
#include <csignal>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <exception>
#include <fstream>
#include <iomanip>
#include <iostream>
#include <limits>
#include <new>
#include <optional>
#include <sstream>
#include <stdexcept>
#include <string>
#include <type_traits>
#include <typeinfo>
#include <utility>
#include <vector>
#if defined(_WIN32)
#include <io.h>
#include <atomic>
#include <chrono>
#include <thread>
#else
#include <signal.h>
#include <unistd.h>
#endif

#include "hotel.hpp"

namespace kitcheck {

constexpr int kSeconds = 10;                      // the most time one check may take
constexpr std::size_t kMaxOutput = 200000;        // the most a check lets your code print

// ---------------------------------------------------------------- what a check can report
struct Failed : std::runtime_error {
    using std::runtime_error::runtime_error;
};
struct TooMuchOutput : std::runtime_error {
    TooMuchOutput() : std::runtime_error("") {}
};
struct TypingUsedUp : std::runtime_error {
    TypingUsedUp() : std::runtime_error("") {}
};
struct ReadKeyboard : std::runtime_error {
    ReadKeyboard() : std::runtime_error("") {}
};

void expect(bool ok, const std::string& message) {
    if (!ok) throw Failed(message);
}

// ---------------------------------------------------------------- how values look in a FAIL line
std::string show(const std::string& text) {
    std::string out = "\"";
    for (char c : text) {
        if (c == '\n') out += "\\n";
        else if (c == '\t') out += "\\t";
        else if (c == '"') out += "\\\"";
        else out += c;
    }
    return out + "\"";
}
std::string show(const char* text) { return show(std::string(text)); }
std::string show(char c) { return std::string("'") + c + "'"; }
std::string show(bool b) { return b ? "true" : "false"; }
std::string show(double x) {
    if (std::isnan(x)) return "nan";
    if (std::isinf(x)) return x > 0 ? "inf" : "-inf";
    std::ostringstream s;
    s << std::setprecision(12) << x;
    return s.str();
}
template <class T>
std::enable_if_t<std::is_integral_v<T>, std::string> show(T value) { return std::to_string(value); }
template <class T>
std::string show(const std::optional<T>& value) { return value ? show(*value) : "nothing (std::nullopt)"; }
template <class T>
std::string show(const std::vector<T>& values) {
    std::string out = "{";
    for (std::size_t i = 0; i < values.size(); ++i) out += (i ? ", " : "") + show(values[i]);
    return out + "}";
}

// ---------------------------------------------------------------- text helpers
bool contains(const std::string& text, const std::string& part) { return text.find(part) != std::string::npos; }

std::string lower(std::string text) {
    for (char& c : text) c = static_cast<char>(std::tolower(static_cast<unsigned char>(c)));
    return text;
}

int count(const std::string& text, const std::string& part) {
    int n = 0;
    for (std::size_t at = text.find(part); at != std::string::npos; at = text.find(part, at + part.size())) ++n;
    return n;
}

std::vector<std::string> lines_of(const std::string& text) {
    std::vector<std::string> lines;
    std::istringstream in(text);
    for (std::string line; std::getline(in, line);) lines.push_back(line);
    return lines;
}

// The last few lines of a screen, to show in a FAIL line.
std::string tail(const std::string& screen, std::size_t n = 6) {
    std::vector<std::string> lines = lines_of(screen);
    while (!lines.empty() && lines.back().find_first_not_of(' ') == std::string::npos) lines.pop_back();
    if (lines.empty()) return "\n| (nothing was printed)";
    std::string out;
    for (std::size_t i = lines.size() > n ? lines.size() - n : 0; i < lines.size(); ++i) {
        std::string line = lines[i].size() > 88 ? lines[i].substr(0, 85) + "..." : lines[i];
        out += "\n| " + line;
    }
    return out;
}

bool near(double a, double b, double tolerance = 1e-9) {
    return std::fabs(a - b) <= tolerance * std::max(1.0, std::max(std::fabs(a), std::fabs(b)));
}

// ---------------------------------------------------------------- files
std::string read_file(const std::string& path) {
    std::ifstream file(path, std::ios::binary);
    if (!file) throw Failed("could not open " + path + ": run check in the starter folder (the one with check.cpp)");
    std::ostringstream text;
    text << file.rdbuf();
    std::string s = text.str();
    s.erase(std::remove(s.begin(), s.end(), '\r'), s.end());
    return s;
}

void write_file(const std::string& path, const std::string& text) {
    std::ofstream file(path, std::ios::binary);
    file << text;
}

// A file in this folder for one check, deleted when the check ends. .gitignore keeps check-temp-* out of git.
struct TempFile {
    std::string path;
    explicit TempFile(const std::string& name, const std::string& text = "") : path("check-temp-" + name) {
        std::remove(path.c_str());
        if (!text.empty()) write_file(path, text);
    }
    ~TempFile() { std::remove(path.c_str()); }
    TempFile(const TempFile&) = delete;
    TempFile& operator=(const TempFile&) = delete;
};

// ---------------------------------------------------------------- a pretend keyboard and screen
// Screen collects what your code prints. It stops a check that prints far too much (a loop that never ends).
class Screen : public std::streambuf {
public:
    std::string text;

protected:
    int_type overflow(int_type ch) override {
        if (traits_type::eq_int_type(ch, traits_type::eof())) return traits_type::not_eof(ch);
        if (text.size() >= kMaxOutput) throw TooMuchOutput();
        text.push_back(traits_type::to_char_type(ch));
        return ch;
    }
    std::streamsize xsputn(const char* s, std::streamsize n) override {
        if (text.size() + static_cast<std::size_t>(n) > kMaxOutput) throw TooMuchOutput();
        text.append(s, static_cast<std::size_t>(n));
        return n;
    }
};

// Keys hands your code one typed line at a time, like a person pressing Enter, and shows each line on the
// screen when your code reads it. After the last line it says "end of input", the way Ctrl+Z or Ctrl+D does.
class Keys : public std::streambuf {
public:
    Keys(std::vector<std::string> lines, Screen* echo) : lines_(std::move(lines)), echo_(echo) {}

protected:
    int_type underflow() override {
        if (gptr() < egptr()) return traits_type::to_int_type(*gptr());
        if (next_ >= lines_.size()) {
            if (++reads_after_end_ > 200) throw TypingUsedUp();
            return traits_type::eof();
        }
        line_ = lines_[next_++] + "\n";
        if (echo_) echo_->text += line_;
        setg(&line_[0], &line_[0], &line_[0] + line_.size());
        return traits_type::to_int_type(*gptr());
    }

private:
    std::vector<std::string> lines_;
    Screen* echo_;
    std::size_t next_ = 0;
    int reads_after_end_ = 0;
    std::string line_;
};

// A session: in is the keyboard (the lines you give), out is the screen. screen() is everything shown,
// typed lines included, as a terminal would show it.
struct Session {
    Screen shown;
    Keys keys;
    std::istream in;
    std::ostream out;
    explicit Session(std::vector<std::string> typed = {})
        : keys(std::move(typed), &shown), in(&keys), out(&shown) {
        in.exceptions(std::ios::badbit);
        out.exceptions(std::ios::badbit);
    }
    const std::string& screen() const { return shown.text; }
};

// Stands in for std::cin during a check: the checks type through the in stream your functions receive.
class NoKeyboard : public std::streambuf {
protected:
    int_type underflow() override { throw ReadKeyboard(); }
};

// ---------------------------------------------------------------- the list of checks
struct Check {
    std::string name;
    void (*fn)();
};

std::vector<Check>& all_checks() {
    static std::vector<Check> list;
    return list;
}

bool add(const char* name, void (*fn)()) {
    all_checks().push_back({name, fn});
    return true;
}

#define KIT_JOIN2(a, b) a##b
#define KIT_JOIN(a, b) KIT_JOIN2(a, b)
#define CHECK(name)                                                                                    \
    static void KIT_JOIN(kit_check_, __LINE__)();                                                     \
    [[maybe_unused]] static const bool KIT_JOIN(kit_added_, __LINE__) =                               \
        add(name, KIT_JOIN(kit_check_, __LINE__));                                                     \
    static void KIT_JOIN(kit_check_, __LINE__)()

// ---------------------------------------------------------------- the checks for this task
const char* const kRooms =
    "number,type,rate\n"
    "101,Single,1800\n"
    "102,Single,1800\n"
    "204,Double,2600\n"
    "310,Suite,6500\n";
const char* const kGuests =
    "id,name,phone\n"
    "G001,Meera Nair,9000000101\n"
    "G002,Kabir Mehta,9000000102\n"
    "G003,Zoya Khan,9000000103\n";
const char* const kBookings =
    "id,room,guest,check_in,check_out,status\n"
    "B0001,101,G001,2026-11-28,2026-12-01,checked-out\n"
    "B0002,204,G002,2026-12-20,2026-12-23,booked\n"
    "B0003,310,G003,2026-12-24,2026-12-27,booked\n";

// Three small files for one check, named check-temp-rooms.csv and so on: load("check-temp-") reads them.
struct SmallHotel {
    TempFile rooms, guests, bookings;
    explicit SmallHotel(const std::string& r = kRooms, const std::string& g = kGuests,
                        const std::string& b = kBookings)
        : rooms("rooms.csv", r), guests("guests.csv", g), bookings("bookings.csv", b) {}
};

Hotel loaded() {
    Hotel hotel;
    std::string problem = hotel.load("check-temp-");
    expect(problem.empty(), "load(\"check-temp-\") said " + show(problem) + " for three good files");
    return hotel;
}

std::string outcome_text(const Outcome& o) { return "{" + show(o.ok) + ", " + show(o.text) + "}"; }

std::vector<std::string> ids(const std::vector<Booking>& list) {
    std::vector<std::string> out;
    for (const Booking& b : list) out.push_back(b.id);
    return out;
}

CHECK("Room and Guest give back the details they were made with") {
    Room r(204, "Double", 2600);
    Guest g("G007", "Tara Iyer", "9000000107");
    expect(r.number() == 204 && r.type() == "Double" && r.rate() == 2600, "Room(204, \"Double\", 2600) changed");
    expect(g.id() == "G007" && g.name() == "Tara Iyer" && g.phone() == "9000000107", "the Guest changed");
}

CHECK("dates_clash: stays that need the room on the same night clash") {
    const char* const cases[][4] = {{"2026-12-20", "2026-12-23", "2026-12-22", "2026-12-25"},
                                    {"2026-12-22", "2026-12-25", "2026-12-20", "2026-12-23"},
                                    {"2026-12-20", "2026-12-23", "2026-12-21", "2026-12-22"},
                                    {"2026-12-20", "2026-12-23", "2026-12-20", "2026-12-23"},
                                    {"2026-12-30", "2027-01-02", "2027-01-01", "2027-01-03"}};
    for (const auto& c : cases)
        expect(dates_clash(c[0], c[1], c[2], c[3]),
               std::string("a stay from ") + c[0] + " to " + c[1] + " and one from " + c[2] + " to " + c[3] +
                   " share a night, so they clash; dates_clash gave false");
}

CHECK("dates_clash: back-to-back and separate stays do not clash") {
    const char* const cases[][4] = {{"2026-12-20", "2026-12-23", "2026-12-23", "2026-12-25"},
                                    {"2026-12-23", "2026-12-25", "2026-12-20", "2026-12-23"},
                                    {"2026-12-01", "2026-12-03", "2026-12-10", "2026-12-12"},
                                    {"2026-12-31", "2027-01-01", "2026-12-30", "2026-12-31"}};
    for (const auto& c : cases)
        expect(!dates_clash(c[0], c[1], c[2], c[3]),
               std::string("a stay from ") + c[0] + " to " + c[1] + " and one from " + c[2] + " to " + c[3] +
                   " share no night, so they do not clash; dates_clash gave true");
}

CHECK("load reads the rooms, guests and bookings") {
    SmallHotel files;
    Hotel h = loaded();
    expect(h.rooms().size() == 4 && h.guests().size() == 3 && h.bookings().size() == 3,
           "expected 4 rooms, 3 guests and 3 bookings; load gave " + show(int(h.rooms().size())) + ", " +
               show(int(h.guests().size())) + " and " + show(int(h.bookings().size())));
    expect(h.guest("G002") && h.guest("G002")->name() == "Kabir Mehta" && h.guest("G002")->phone() == "9000000102",
           "guest G002 should be Kabir Mehta, 9000000102");
    const Booking& b = h.bookings()[1];
    expect(b.id == "B0002" && b.room == 204 && b.guest == "G002" && b.check_in == "2026-12-20" &&
               b.check_out == "2026-12-23" && !b.checked_out,
           "the second booking should be B0002: room 204, G002, 2026-12-20 to 2026-12-23, booked");
    expect(h.bookings()[0].checked_out, "B0001's status is checked-out, so checked_out should be true");
}

CHECK("load names the file and the line of a bad line") {
    {
        SmallHotel files(kRooms, "id,name,phone\nG001,Meera Nair,9000000101\nG002,Kabir Mehta\n");
        std::string problem = Hotel().load("check-temp-");
        expect(contains(problem, "check-temp-guests.csv") && contains(problem, "line 3"),
               "a guests.csv line 3 with two fields should give a message naming check-temp-guests.csv and "
               "line 3; load said " + show(problem));
    }
    {
        SmallHotel files(kRooms, kGuests, std::string(kBookings) + "B0004,204,G001,2026-12-28,2026-13-01,booked\n");
        std::string problem = Hotel().load("check-temp-");
        expect(contains(problem, "check-temp-bookings.csv") && contains(problem, "line 5") &&
                   contains(problem, "2026-13-01"),
               "bookings.csv line 5 has the date 2026-13-01; the message should name the file, line 5 and the "
               "date. load said " + show(problem));
    }
}

CHECK("load turns down a booking for a room or a guest that does not exist") {
    {
        SmallHotel files(kRooms, kGuests, std::string(kBookings) + "B0004,999,G001,2026-12-28,2026-12-30,booked\n");
        std::string problem = Hotel().load("check-temp-");
        expect(contains(problem, "line 5") && contains(problem, "999"),
               "room 999 is not in rooms.csv; load should name line 5 and room 999. It said " + show(problem));
    }
    {
        SmallHotel files(kRooms, kGuests, std::string(kBookings) + "B0004,101,G999,2026-12-28,2026-12-30,booked\n");
        std::string problem = Hotel().load("check-temp-");
        expect(contains(problem, "line 5") && contains(problem, "G999"),
               "guest G999 is not in guests.csv; load should name line 5 and G999. It said " + show(problem));
    }
}

CHECK("load says which file it cannot open") {
    TempFile rooms("rooms.csv", kRooms), guests("guests.csv", kGuests), none("bookings.csv");   // no file
    std::string problem = Hotel().load("check-temp-");
    expect(contains(problem, "check-temp-bookings.csv"),
           "with no bookings file, load should name check-temp-bookings.csv; it said " + show(problem));
}

CHECK("save writes the guests and the bookings, each with its header line first") {
    SmallHotel files;
    Hotel h = loaded();
    std::string problem = h.save("check-temp-");
    expect(problem.empty(), "save(\"check-temp-\") said " + show(problem));
    std::vector<std::string> b = lines_of(read_file("check-temp-bookings.csv"));
    std::vector<std::string> g = lines_of(read_file("check-temp-guests.csv"));
    expect(!b.empty() && b[0] == "id,room,guest,check_in,check_out,status",
           "check-temp-bookings.csv should start with its header line; it starts " + show(b.empty() ? "" : b[0]));
    expect(b.size() >= 4 && b[1] == "B0001,101,G001,2026-11-28,2026-12-01,checked-out" &&
               b[2] == "B0002,204,G002,2026-12-20,2026-12-23,booked",
           "the bookings file should hold B0001 and B0002 as they were read. It holds " + show(b));
    expect(g.size() == 4 && g[0] == "id,name,phone" && g[2] == "G002,Kabir Mehta,9000000102",
           "the guests file should be the header and three guests. It holds " + show(g));
}

CHECK("save and load again give back the same hotel, new booking and guest included") {
    SmallHotel files;
    Hotel h = loaded();
    h.add_guest("Tara Iyer", "9000000104");
    h.book(102, "G004", "2026-12-24", "2026-12-26");
    h.save("check-temp-");
    Hotel again = loaded();
    expect(again.guests().size() == 4 && again.bookings().size() == 4,
           "after a new guest and a new booking, save then load should give 4 guests and 4 bookings; it gave " +
               show(int(again.guests().size())) + " and " + show(int(again.bookings().size())));
    if (again.bookings().size() == 4) {
        const Booking& b = again.bookings()[3];
        expect(b.id == "B0004" && b.room == 102 && b.guest == "G004" && b.check_in == "2026-12-24",
               "the new booking should come back as B0004, room 102, G004, from 2026-12-24");
    }
}

CHECK("book: a free room gets the next booking number") {
    SmallHotel files;
    Hotel h = loaded();
    Outcome o = h.book(102, "G003", "2026-12-24", "2026-12-26");
    expect(o.ok && o.text == "B0004", "book(102, \"G003\", \"2026-12-24\", \"2026-12-26\") gave " +
                                          outcome_text(o) + "; expected {true, \"B0004\"}");
    expect(h.bookings().size() == 4 && h.bookings().back().room == 102 && h.bookings().back().guest == "G003" &&
               h.bookings().back().check_out == "2026-12-26" && !h.bookings().back().checked_out,
           "the new booking should be added at the end: room 102, G003, to 2026-12-26, not checked out");
}

CHECK("book: an unknown room or guest is turned down") {
    SmallHotel files;
    Hotel h = loaded();
    Outcome o = h.book(999, "G001", "2026-12-24", "2026-12-26");
    expect(!o.ok && contains(o.text, "999"), "room 999 does not exist; book gave " + outcome_text(o));
    o = h.book(102, "G999", "2026-12-24", "2026-12-26");
    expect(!o.ok && contains(o.text, "G999"), "guest G999 does not exist; book gave " + outcome_text(o));
    expect(h.bookings().size() == 3, "a booking that was turned down should not be added");
}

CHECK("book: dates that are not a stay are turned down") {
    SmallHotel files;
    Hotel h = loaded();
    const char* const cases[][2] = {{"2026-02-29", "2026-03-02"}, {"24-12-2026", "26-12-2026"},
                                    {"2026-12-24", "2026-12-24"}, {"2026-12-26", "2026-12-24"}};
    for (const auto& c : cases) {
        Outcome o = h.book(102, "G001", c[0], c[1]);
        expect(!o.ok, std::string("a stay from ") + c[0] + " to " + c[1] + " should be turned down; book gave " +
                          outcome_text(o));
    }
    expect(h.bookings().size() == 3, "a booking that was turned down should not be added");
}

CHECK("book: a double booking is turned down, naming the booking in the way") {
    SmallHotel files;
    Hotel h = loaded();
    Outcome o = h.book(204, "G001", "2026-12-22", "2026-12-24");
    expect(!o.ok && contains(o.text, "B0002"),
           "room 204 is booked from 2026-12-20 to 2026-12-23 (B0002), so 2026-12-22 to 2026-12-24 should be "
           "turned down, naming B0002; book gave " + outcome_text(o));
    o = h.book(310, "G001", "2026-12-20", "2026-12-28");
    expect(!o.ok && contains(o.text, "B0003"),
           "a long stay around B0003 (2026-12-24 to 2026-12-27) should be turned down too; book gave " +
               outcome_text(o));
}

CHECK("book: back-to-back stays and checked-out bookings do not block a room") {
    SmallHotel files;
    Hotel h = loaded();
    Outcome o = h.book(204, "G001", "2026-12-23", "2026-12-25");
    expect(o.ok, "B0002 leaves room 204 on the morning of 2026-12-23, so a stay from that day is fine; book "
                 "gave " + outcome_text(o));
    o = h.book(101, "G002", "2026-11-29", "2026-11-30");
    expect(o.ok, "B0001 in room 101 is checked out, so it no longer holds the room; book gave " +
                     outcome_text(o));
}

CHECK("check_out marks the booking and gives the bill") {
    SmallHotel files;
    Hotel h = loaded();
    Outcome o = h.check_out("B0002");
    expect(o.ok && contains(o.text, "3 nights") && contains(o.text, "Rs 7800"),
           "B0002 is 3 nights in room 204 at Rs 2600: the bill should say 3 nights and Rs 7800; check_out "
           "gave " + outcome_text(o));
    expect(h.bookings()[1].checked_out, "after check_out(\"B0002\"), B0002 should be checked out");
    o = h.check_out("b0003");
    expect(o.ok && contains(o.text, "Rs 19500"),
           "b0003 is B0003 (any case): 3 nights at Rs 6500 is Rs 19500; check_out gave " + outcome_text(o));
}

CHECK("check_out turns down an unknown booking and one already checked out") {
    SmallHotel files;
    Hotel h = loaded();
    Outcome o = h.check_out("B0099");
    expect(!o.ok && contains(o.text, "B0099"), "there is no B0099; check_out gave " + outcome_text(o));
    o = h.check_out("B0001");
    expect(!o.ok && contains(o.text, "already"), "B0001 is already checked out; check_out gave " + outcome_text(o));
}

CHECK("find: by booking number, in any case") {
    SmallHotel files;
    Hotel h = loaded();
    std::vector<std::string> got = ids(h.find("b0002"));
    expect(got == std::vector<std::string>{"B0002"}, "find(\"b0002\") gave " + show(got) + "; expected B0002");
    got = ids(h.find("B0003"));
    expect(got == std::vector<std::string>{"B0003"}, "find(\"B0003\") gave " + show(got) + "; expected B0003");
}

CHECK("find: by part of a guest's name or phone, and nothing for blank text") {
    SmallHotel files;
    Hotel h = loaded();
    const std::pair<const char*, std::vector<std::string>> cases[] = {
        {"mehta", {"B0002"}}, {"NAIR", {"B0001"}}, {"zoya k", {"B0003"}}, {"0103", {"B0003"}},
        {"9000000", {"B0001", "B0002", "B0003"}}, {"", {}}, {"   ", {}}, {"zzz", {}}};
    for (const auto& [text, want] : cases) {
        std::vector<std::string> got = ids(h.find(text));
        expect(got == want, "find(" + show(text) + ") gave " + show(got) + "; expected " + show(want));
    }
}

CHECK("free_rooms lists only the rooms with no clash") {
    SmallHotel files;
    Hotel h = loaded();
    std::vector<int> got;
    for (const Room& r : h.free_rooms("2026-12-21", "2026-12-25")) got.push_back(r.number());
    expect(got == std::vector<int>{101, 102},
           "from 2026-12-21 to 2026-12-25, rooms 204 (B0002) and 310 (B0003) are taken, so the free rooms are "
           "101 and 102; free_rooms gave " + show(got));
}

CHECK("the menu: a booking made at the desk is in bookings.csv after 0") {
    SmallHotel files;
    Session s({"2", "102", "g003", "2026-12-24", "2026-12-26", "0"});
    int code = run(s.in, s.out, "check-temp-");
    expect(code == 0 && contains(s.screen(), "Booked B0004"),
           "choosing 2, then 102, g003 and two dates should say \"Booked B0004\". The screen:" + tail(s.screen(), 6));
    expect(contains(read_file("check-temp-bookings.csv"), "B0004,102,G003,2026-12-24,2026-12-26,booked"),
           "after 0, check-temp-bookings.csv should hold B0004,102,G003,2026-12-24,2026-12-26,booked");
}

// ---------------------------------------------------------------- running them
const char* running = nullptr;        // the check that is running now
std::size_t running_no = 0;
bool on_terminal = false;

const char* const kCrashMemory =
    "your code crashed the program: it used memory it does not own. Usual causes: an index past\n"
    "        the end of an array or vector, a pointer to nothing (nullptr), an object already deleted,\n"
    "        or a function that keeps calling itself.";
const char* const kCrashDivide =
    "your code crashed the program: a whole number was divided by zero. Check the number before\n"
    "        you divide with / or %.";
const char* const kCrashStack =
    "your code crashed the program: the stack ran out, which usually means a function keeps calling\n"
    "        itself and never reaches the case that stops it.";
const char* const kCrashAbort =
    "your code stopped the program (abort). Read any message printed just above. Usual causes: * or\n"
    "        .value() on an empty std::optional, an index past the end of a vector, an exception thrown\n"
    "        out of a destructor, or memory deleted twice.";
const char* const kCrashOther = "your code crashed the program.";
const char* const kTooSlow =
    "still running after 10 seconds: look for a loop that never ends. A stream that failed (for\n"
    "        example after letters where a number was expected) and was never cleared is the usual cause.";

void raw_write(const char* text) {    // safe to use while the program is crashing
#if defined(_WIN32)
    int ignored = _write(1, text, static_cast<unsigned>(std::strlen(text)));
#else
    ssize_t ignored = ::write(1, text, std::strlen(text));
#endif
    (void)ignored;
}

[[noreturn]] void stop(const char* why) {
    raw_write(on_terminal ? "\r  FAIL  " : "  FAIL  ");
    raw_write(running ? running : "(between two checks)");
    raw_write("\n        ");
    raw_write(why);
    char line[160];
    std::snprintf(line, sizeof line, "\n\nThe checks stopped at check %u of %u. Fix this one, then build check "
                  "and run it again.\n", static_cast<unsigned>(running_no),
                  static_cast<unsigned>(all_checks().size()));
    raw_write(line);
    std::_Exit(1);
}

extern "C" void kit_on_signal(int sig) {
    if (sig == SIGABRT) stop(kCrashAbort);
    if (sig == SIGFPE) stop(kCrashDivide);
    if (sig == SIGSEGV) stop(kCrashMemory);
#if !defined(_WIN32)
    if (sig == SIGBUS) stop(kCrashMemory);
    if (sig == SIGALRM) stop(kTooSlow);
#endif
    stop(kCrashOther);
}

#if defined(_WIN32)
// Windows reports a crash as an exception code, not a signal. The first field of EXCEPTION_POINTERS
// points to an EXCEPTION_RECORD, whose first field is that code.
}  // namespace kitcheck
struct _EXCEPTION_POINTERS;
typedef long(__stdcall* KitCrashFilter)(struct _EXCEPTION_POINTERS*);
extern "C" __declspec(dllimport) KitCrashFilter __stdcall SetUnhandledExceptionFilter(KitCrashFilter);
namespace kitcheck {

long __stdcall on_crash(struct _EXCEPTION_POINTERS* info) {
    unsigned long code = **reinterpret_cast<unsigned long**>(info);
    if (code == 0xC0000005UL) stop(kCrashMemory);   // access violation
    if (code == 0xC0000094UL) stop(kCrashDivide);   // integer divide by zero
    if (code == 0xC00000FDUL) stop(kCrashStack);    // stack overflow
    stop(kCrashOther);
}

std::atomic<long long> deadline{0};   // milliseconds on the steady clock; 0 while no check runs

long long now_ms() {
    using namespace std::chrono;
    return duration_cast<milliseconds>(steady_clock::now().time_since_epoch()).count();
}
void watch_for_crashes() {
    SetUnhandledExceptionFilter(on_crash);
    std::signal(SIGABRT, kit_on_signal);
    std::thread([] {
        for (;;) {
            std::this_thread::sleep_for(std::chrono::milliseconds(100));
            long long at = deadline.load();
            if (at && now_ms() > at) stop(kTooSlow);
        }
    }).detach();
}
void arm() { deadline = now_ms() + kSeconds * 1000LL; }
void disarm() { deadline = 0; }
#else
void watch_for_crashes() {
    static char spare_stack[1 << 16];     // the crash report needs a stack even when the stack ran out
    stack_t spare;
    std::memset(&spare, 0, sizeof spare);
    spare.ss_sp = spare_stack;
    spare.ss_size = sizeof spare_stack;
    sigaltstack(&spare, nullptr);
    struct sigaction action;
    std::memset(&action, 0, sizeof action);
    action.sa_handler = kit_on_signal;
    sigemptyset(&action.sa_mask);
    action.sa_flags = SA_ONSTACK;
    for (int sig : {SIGSEGV, SIGBUS, SIGFPE, SIGABRT, SIGALRM}) sigaction(sig, &action, nullptr);
}
void arm() { alarm(kSeconds); }
void disarm() { alarm(0); }
#endif

std::string kind_of(const std::exception& e) {
    if (dynamic_cast<const std::invalid_argument*>(&e)) return "std::invalid_argument";
    if (dynamic_cast<const std::out_of_range*>(&e)) return "std::out_of_range";
    if (dynamic_cast<const std::length_error*>(&e)) return "std::length_error";
    if (dynamic_cast<const std::domain_error*>(&e)) return "std::domain_error";
    if (dynamic_cast<const std::logic_error*>(&e)) return "std::logic_error";
    if (dynamic_cast<const std::overflow_error*>(&e)) return "std::overflow_error";
    if (dynamic_cast<const std::range_error*>(&e)) return "std::range_error";
    if (dynamic_cast<const std::ios_base::failure*>(&e)) return "std::ios_base::failure";
    if (dynamic_cast<const std::runtime_error*>(&e)) return "std::runtime_error";
    if (dynamic_cast<const std::bad_alloc*>(&e)) return "std::bad_alloc";
    if (dynamic_cast<const std::bad_cast*>(&e)) return "std::bad_cast";
    return "an exception";
}

std::string explain_current() {
    try {
        throw;
    } catch (const Failed& e) {
        return e.what();
    } catch (const TooMuchOutput&) {
        return "your code printed more than 200,000 characters, so a loop probably never ends. A stream that "
               "failed (for example after letters where a number was expected) and was never cleared is the "
               "usual cause.";
    } catch (const TypingUsedUp&) {
        return "your code kept reading after the typing ran out. When reading fails at the end of input, leave "
               "the loop.";
    } catch (const ReadKeyboard&) {
        return "your code read from std::cin. Read from the in stream your function receives, so the checks "
               "(and anything else) can type into it.";
    } catch (const std::logic_error& e) {
        std::string what = e.what();
        if (what.rfind("TODO ", 0) == 0) return "not written yet: " + what;
        return "your code threw " + kind_of(e) + ": " + what;
    } catch (const std::bad_optional_access&) {
        return "your code threw std::bad_optional_access: it used .value() on an empty std::optional.";
    } catch (const std::exception& e) {
        return "your code threw " + kind_of(e) + ": " + e.what();
    } catch (...) {
        return "your code threw something that is not a std::exception.";
    }
}

// Lines of at most 92 characters, so the report fits a terminal 100 characters wide. Lines that start
// with "| " show your program's screen and stay as they are.
std::string wrap(const std::string& text, std::size_t width = 92) {
    std::string out;
    for (const std::string& line : lines_of(text)) {
        if (!out.empty()) out += "\n";
        if (line.rfind("| ", 0) == 0 || line.size() <= width) {
            out += line;
            continue;
        }
        std::string rest = line;
        while (rest.size() > width) {
            std::size_t cut = rest.rfind(' ', width);
            if (cut == std::string::npos || cut == 0) cut = width;
            out += rest.substr(0, cut) + "\n";
            rest = rest.substr(rest[cut] == ' ' ? cut + 1 : cut);
        }
        out += rest;
    }
    return out;
}

void say(const std::string& text) {
    std::fputs(text.c_str(), stdout);
    std::fflush(stdout);
}

int run_all() {
#if defined(_WIN32)
    on_terminal = _isatty(_fileno(stdout)) != 0;
#else
    on_terminal = isatty(fileno(stdout)) != 0;
#endif
    watch_for_crashes();
    std::streambuf* real_cout = std::cout.rdbuf();
    std::streambuf* real_cerr = std::cerr.rdbuf();
    std::streambuf* real_clog = std::clog.rdbuf();
    std::streambuf* real_cin = std::cin.rdbuf();

    say("Checking your code\n\n");
    std::size_t passed = 0;
    for (const Check& c : all_checks()) {
        running = c.name.c_str();
        ++running_no;
        if (on_terminal) say("  ....  " + c.name);
        Screen stray;
        NoKeyboard no_keys;
        std::cout.rdbuf(&stray);
        std::cerr.rdbuf(&stray);
        std::clog.rdbuf(&stray);
        std::cin.rdbuf(&no_keys);
        std::cin.exceptions(std::ios::badbit);
        std::string problem;
        arm();
        try {
            c.fn();
        } catch (...) {
            problem = explain_current();
            if (problem.empty()) problem = "failed";
        }
        disarm();
        std::cout.rdbuf(real_cout);
        std::cerr.rdbuf(real_cerr);
        std::clog.rdbuf(real_clog);
        std::cin.rdbuf(real_cin);
        std::cin.exceptions(std::ios::goodbit);
        std::cin.clear();
        if (!problem.empty() && !stray.text.empty() && problem.rfind("not written yet", 0) != 0)
            problem += "\n(Your code also printed to std::cout. Print to the out stream your function receives.)";
        std::string line = (on_terminal ? "\r" : "") + std::string(problem.empty() ? "  PASS  " : "  FAIL  ") + c.name;
        if (!problem.empty()) {
            for (const std::string& part : lines_of(wrap(problem))) line += "\n        " + part;
        } else {
            ++passed;
        }
        say(line + "\n");
    }
    running = nullptr;
    say("\n" + std::to_string(passed) + " of " + std::to_string(all_checks().size()) + " checks passed.\n");
    if (passed == all_checks().size())
        say("Your code does everything the checker tests. Now work through the test plan in the guide.\n");
    std::fflush(nullptr);
    std::_Exit(passed == all_checks().size() ? 0 : 1);
}

}  // namespace kitcheck

int main() { return kitcheck::run_all(); }
