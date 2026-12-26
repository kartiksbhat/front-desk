// main.cpp: starts Front Desk with the files in the data folder. Run the program from the folder that
// holds data/. The check program passes files of its own instead. You do not need to change this file.
#include <exception>
#include <iostream>

#include "hotel.hpp"

int main() {
    try {
        return run(std::cin, std::cout, "data/");
    } catch (const std::exception& e) {
        std::cerr << "Front Desk stopped: " << e.what() << '\n';
        return 1;
    }
}
