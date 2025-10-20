#pragma once

#include <filesystem>
#include "helper.hxx"

struct TreeEntry {
    int mode;
    std::string name;
    std::string hash;
};

bool git_init();
bool cat_file(int argc, char* argv[]);
bool hash_object(int argc, char* argv[]);
bool ls_tree(int argc, char* argv[]);