#pragma once
#include <istream>
#include <ostream>
#include <string>

struct Options
{
    std::string format = "default";
    std::string levels;   // "ERROR,WARNING", empty = all
    std::string grep, exclude;
    std::string from, to;
    std::string report = "text";
    std::string ai;       // "", "claude", "gemini" or "ollama"
    std::string aiKey;    // API key; empty = take it from the environment
};

// Facade: parse -> filter -> count -> diagnose -> report. Used by both the CLI and the GUI.
// Throws std::exception on bad options. Warnings (e.g. AI failure) go to `warnings`.
void runPipeline(const Options& opt, std::istream& in, std::ostream& out, std::string& warnings);
