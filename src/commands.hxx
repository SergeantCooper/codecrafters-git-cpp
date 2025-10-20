#pragma once

#include <filesystem>
#include "helper.hxx"

constexpr const char* indexPath = ".git/index";
constexpr const char* indexSignature = "DIRC";

struct TreeEntry {
    std::string mode;
    std::string name;
    std::string hash;
};

struct IndexEntry {
    uint32_t ctime_s;
    uint32_t ctime_n;
    uint32_t mtime_s;
    uint32_t mtime_n;
    uint32_t dev;
    uint32_t ino;
    uint32_t mode;
    uint32_t uid;
    uint32_t gid;
    uint32_t size;
    byte sha1[20];
    uint32_t flags;
    std::string path;
};

bool read_index(std::vector<IndexEntry>& entries);

bool git_init();
bool cat_file(const std::string& hash, std::vector<byte>& content);
bool hash_object(const std::string& path, std::string& hash);
bool ls_tree(const std::string& hash, std::vector<TreeEntry>& entries);
bool write_tree(std::string& hash);