cmake_minimum_required(VERSION 3.20)

project(StickyNotes VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

qt_standard_project_setup()

add_library(notes-core STATIC
    src/MainWindow.cpp
    src/MainWindow.h
    src/LinkHandler.h
    src/LinkHandler.cpp
    src/LinkDialog.h
    src/LinkDialog.cpp
    src/Markdown.cpp
    src/Markdown.h
    src/MarkdownEditor.cpp
    src/MarkdownEditor.h
    src/NoteWidget.cpp
    src/NoteWidget.h
    src/Database.cpp
    src/Database.h
    src/SearchDialog.cpp
    src/SearchDialog.h
    src/SearchResultWidget.h
    src/SearchResultWidget.cpp
    src/NoteView.h
    src/NoteGroupManager.h
    src/NoteGroupManager.cpp
    src/NoteModel.h
    src/NoteModel.cpp
    src/NoteView.cpp
    src/EmbeddedNoteWidget.h
    src/EmbeddedNoteWidget.cpp
)

target_link_libraries(notes-core
    PUBLIC
        Qt6::Widgets
        Qt6::Sql
)

target_include_directories(notes-core PUBLIC src)
qt_add_executable(sticky-notes src/main.cpp)
target_link_libraries(sticky-notes PRIVATE notes-core)

include(CTest)
if(BUILD_TESTING)
    find_package(Qt6 REQUIRED COMPONENTS Test)
    qt_add_executable(notes-tests tests/NotesTest.cpp)
    target_link_libraries(notes-tests PRIVATE notes-core Qt6::Test)
    add_test(NAME notes-tests COMMAND notes-tests -platform offscreen)
endif()
