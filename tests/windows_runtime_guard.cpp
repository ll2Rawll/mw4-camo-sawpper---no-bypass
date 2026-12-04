#include "camo/runtime_api.hpp"
#include <iostream>

// Runs as this test executable, never inside a game. It must fail the exact-file
// hash gate before creating a hook. Run with CTest on Windows after a native build.
int main() {
    const auto result = CamoInitialize();
    if (result != static_cast<std::uint32_t>(CamoRuntimeStatus::wrong_build) ||
        CamoSelectNext() || CamoSelectId(1) || CamoGetSelectedId() != 0 ||
        CamoGetAppliedRebuildCount() != 0 || CamoGetPendingAction() != 0 ||
        CamoOpenPlayerInterface(nullptr) != static_cast<std::uint32_t>(CamoRuntimeStatus::wrong_build)) {
        std::cerr << "Runtime failed to reject an unrelated host executable\n";
        return 1;
    }
    std::cout << "Unrelated host rejected before hook installation\n";
    return 0;
}
