#include <iostream>

int main() {
    const auto language = "C++";
    std::cout << "Hello and welcome to " << language << "!\n";

    for (int number = 1; number <= 5; number++) {
        std::cout << "number = " << number << '\n';
    }

    return 0;
}
