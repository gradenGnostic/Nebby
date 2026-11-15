// Whole-archive final link probe. No game kernel or simulated guest execution.
#include <switch.h>
int main() {
    consoleInit(nullptr);
    consoleUpdate(nullptr);
    consoleExit(nullptr);
    return 0;
}
