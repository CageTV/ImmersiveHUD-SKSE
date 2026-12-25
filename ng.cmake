# ImmersiveHUD.dll on alandtse's CommonLibSSE-NG (Skyrim 1.6.1170 and 1.7.x); included by E:/WorkSpace/ng-build/CMakeLists.txt (see ng_plugin there).
# The root CMakeLists.txt is the original build (powerof3-style CommonLibSSE in extern/).
ng_plugin(TARGET ImmersiveHUD NAME ImmersiveHUD VERSION 3.3.0 AUTHOR "Fuzzles" ROOT "${CMAKE_CURRENT_LIST_DIR}"
    SOURCES src/main.cpp src/Compat.cpp src/Events.cpp src/ExternalBars.cpp src/Menu.cpp src/HUDManager.cpp src/MCMGen.cpp src/Settings.cpp src/Utils.cpp
    INCLUDES "${CMAKE_CURRENT_LIST_DIR}/src"
    PCH "${CMAKE_CURRENT_LIST_DIR}/src/PCH.h"
    DEFINES IHUD_NG
    LIBS nlohmann_json::nlohmann_json)
