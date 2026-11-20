include(FetchContent)
set(FAMILYCORE_WITH_QML ON)
if(NOT TARGET Lidar::TaskUI)
    FetchContent_Declare(lidar_familycore
        GIT_REPOSITORY https://github.com/Lateef-ZHOU/TaskCore.git
        GIT_TAG abe45d68ef57f000e96fc8c5503959e0b707b0b8)
    FetchContent_MakeAvailable(lidar_familycore)
endif()
