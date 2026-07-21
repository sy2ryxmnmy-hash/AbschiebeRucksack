/**
 * @file main.cpp
 * @brief Entry point for the AbschiebeRucksack GUI.
 *
 * Keeps almost no logic: it constructs the Application on the stack (RAII owns
 * every resource) and returns its exit code. An optional command-line argument
 * is treated as a dump path to open on startup.
 */
#include "mtk/gui/Application.hpp"

int main(int argc, char** argv) {
    mtk::Application app;
    (void)argc;
    (void)argv;
    return app.run();
}
