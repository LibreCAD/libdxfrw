// SPDX-License-Identifier: GPL-2.0-or-later
#include <iostream>
bool checkPublicPhysicalSourceFileRetry(const char*, const char*);
int main(int argc, char** argv) {
    if (argc != 3) return 2;
    if (!checkPublicPhysicalSourceFileRetry(argv[1], argv[2])) {
        std::cerr << "physical source mutation/retry failed\n";
        return 1;
    }
    return 0;
}
