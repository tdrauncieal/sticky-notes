cmake_minimum_required(VERSION 3.20)

project(StickyNotes VERSION 1.0 LANGUAGES CXX)

set(CMAKE_CXX_STANDARD 20)

find_package(Qt6 REQUIRED COMPONENTS Widgets Sql)

qt_standard_project_setup()

qt_add_executable(sticky-notes
    src/main.cpp
    src/MainWindow.cpp
    src/MainWindow.h
    src/NoteWidget.cpp
    src/NoteWidget.h
    src/Database.cpp
    src/Database.h
    src/SearchDialog.cpp
    src/SearchDialog.h
    src/SearchResultWidget.h
    src/SearchResultWidget.cpp
    src/NoteView.h
    src/NoteView.cpp
    src/EmbeddedNoteWidget.h
    src/EmbeddedNoteWidget.cpp
)

target_link_libraries(sticky-notes
    PRIVATE
        Qt6::Widgets
        Qt6::Sql
)
