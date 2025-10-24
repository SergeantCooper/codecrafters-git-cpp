#pragma once

#include <string>
#include <zlib.h>
#include <vector>
#include <openssl/sha.h>

using byte = unsigned char;

enum ObjectType {

    COMMIT      = 1,
    TREE        = 2,
    BLOB        = 3,
    REF_DELTA   = 7
};

struct TreeEntry {
    std::string mode;
    std::string name;
    std::string hash;
};

struct ObjectHeader
{
    ObjectType type;
    std::vector<byte> data;
};

struct Object
{
    ObjectHeader header;
    std::vector<byte> data;
};

uint32_t read_big_endian32(const byte* data);
uint32_t read_big_endian16(const byte* data);

bool write_object(const std::vector<byte>& objectData, std::string& hash);

int read_file(const std::string& path, std::vector<byte>& data);
int compressZlib(const std::vector<byte>& source, std::vector<byte> &destination);

int decompressZlib(const std::vector<byte>& compressed, std::vector<byte>& decompressed);
int decompressZlib(const byte* compressed, const size_t dataLen, std::vector<byte>& decompressed,
                size_t decompressedSize = 0, size_t* bytesUsed = nullptr);

int decompressObject(const std::string& path, std::vector<byte>& decompressedData);


void computeSha1Digest(const std::vector<byte>& rdata, std::vector<byte>& digest);

int64_t get_current_timestamp();
std::string get_timezone_offset();

bool get_packfile(const std::string &url, std::vector<byte> &packfile, std::string& headCommit);

bool parsePackfileObjects(const byte* objectsData, const size_t dataLen, std::vector<Object>& looseObjects, std::vector<Object>& deltaObjects);

bool createLooseObjects(const std::vector<Object>& objects);
bool createDeltaObjects(const std::vector<Object>& objects);

bool readTree(const std::string& hash, std::vector<TreeEntry>& entries);
bool readObject(const std::string& hash, std::vector<byte>& content, bool includeHeader = false);

bool checkoutCommit(const std::string& commitHash);
