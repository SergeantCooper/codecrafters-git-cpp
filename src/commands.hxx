#pragma once

#include "helper.hxx"

bool git_init();
bool cat_file(const std::string& hash, std::vector<byte>& content);
bool hash_object(const std::string& path, std::string& hash);
bool ls_tree(const std::string& hash, std::vector<TreeEntry>& entries);
bool write_tree(std::string& hash);

bool commit_tree(const std::string& treeHash, const std::string& parentHash, const std::string& message, std::string& hash);

bool clone_url(const std::string& url, const std::string& dirName);
