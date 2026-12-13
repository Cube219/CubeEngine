cmake_minimum_required(VERSION 3.19)

include(FetchContent)

message(STATUS "CubeEngine: Fetching tomlplusplus...")

FetchContent_Declare(
        tomlplusplus
        GIT_REPOSITORY https://github.com/marzer/tomlplusplus.git
        GIT_TAG 2a9b0e63044640a395b332620f55a31b0468c055 # v3.5.2
)
FetchContent_MakeAvailable(tomlplusplus)
