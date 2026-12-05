#include "aurora/domain/BuildInfo.hpp"

#include <iostream>

int main() {
    std::cout << aurora::domain::BuildInfo::appName() << " "
              << aurora::domain::BuildInfo::version() << "\n";
    return 0;
}
