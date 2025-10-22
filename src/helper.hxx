#pragma once

#include <string>
#include <zlib.h>
#include <vector>
#include <openssl/sha.h>

using byte = unsigned char;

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

uint32_t read_big_endian32(const byte* data);
uint32_t read_big_endian16(const byte* data);

bool write_object(const std::vector<byte>& objectData, std::string& hash);

int read_file(const std::string& path, std::vector<byte>& data);
int compressZlib(const std::vector<byte>& source, std::vector<byte> &destination);
int decodeZlib(const std::vector<byte>& compressed, std::vector<byte>& decompressed);
int decompressObject(const std::string& path, std::vector<byte>& decompressedData);

void computeSha1Digest(const std::vector<byte>& rdata, std::vector<byte>& digest);

int64_t get_current_timestamp();
std::string get_timezone_offset();