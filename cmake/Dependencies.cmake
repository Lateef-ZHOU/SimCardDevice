include(FetchContent)
set(FAMILYCORE_WITH_QML ON)
if(NOT TARGET Lidar::TaskUI)
    FetchContent_Declare(lidar_familycore
        GIT_REPOSITORY https://github.com/Lateef-ZHOU/TaskCore.git
        GIT_TAG a9ed65d53db5a5a62caa0d5f94e8dc35a66d63a2)
    FetchContent_MakeAvailable(lidar_familycore)
endif()
