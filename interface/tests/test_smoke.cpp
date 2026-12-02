#include "check.hpp"

void arithmetic_works() {
    CHECK(1+1 == 2);
}

void this_one_fails() {
    CHECK(1+1 == 3); // 일부러 실패 
}

int main() {
    RUN(arithmetic_works);
    RUN(this_one_fails);
    TEST_MAIN_END();
}