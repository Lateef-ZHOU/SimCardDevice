include(FetchContent)
set(FAMILYCORE_WITH_QML ON)
if(NOT TARGET Lidar::TaskUI)
    FetchContent_Declare(lidar_familycore
        GIT_REPOSITORY https://github.com/Lateef-ZHOU/TaskCore.git
        GIT_TAG 3d841103db0280a9b0017a9188f111e53148ad39)
    FetchContent_MakeAvailable(lidar_familycore)
endif()
