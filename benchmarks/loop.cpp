#include <cstdint>
#include <iostream>

int main() {
    std::int64_t sum = 0;
    for (std::int64_t i = 0; i < 10000000; i++) {
        sum = (sum + i) % 1000000007;
    }
    std::cout << sum << '\n';
    return 0;
}
