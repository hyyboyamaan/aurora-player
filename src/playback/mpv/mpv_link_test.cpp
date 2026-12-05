#include <mpv/client.h>

#include <iostream>

int main() {
    const unsigned long version = mpv_client_api_version();
    const unsigned long major = version >> 16U;
    const unsigned long minor = version & 0xFFFFUL;
    std::cout << "libmpv client API version: " << major << "." << minor << "\n";
    return 0;
}
