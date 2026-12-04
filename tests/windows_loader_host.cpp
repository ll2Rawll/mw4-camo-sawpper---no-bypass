#include <windows.h>
int main(int argc, char** argv) {
    if (argc != 3) return 1;
    HANDLE stop = OpenEventA(SYNCHRONIZE, FALSE, argv[1]);
    HANDLE ready = OpenEventA(EVENT_MODIFY_STATE, FALSE, argv[2]);
    if (!stop || !ready) return 2;
    SetEvent(ready);
    const auto result = WaitForSingleObject(stop, 60000);
    CloseHandle(ready); CloseHandle(stop);
    return result == WAIT_OBJECT_0 ? 0 : 3;
}
