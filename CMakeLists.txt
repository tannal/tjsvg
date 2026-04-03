cmake_minimum_required(VERSION 3.15)
project(tjsvg LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# 包含头文件目录
include_directories(include)
add_definitions(-DUNICODE -D_UNICODE)

# 查找系统库
set(LIBS gdiplus user32)

# 源文件
set(SOURCES 
    src/main.cc
    src/SvgLexer.cc
    src/SvgParser.cc
    src/SvgRenderer.cc
    src/SvgSoftwareRenderer.cc
)

add_executable(tjsvg ${SOURCES})
target_link_libraries(tjsvg PRIVATE ${LIBS})