#pragma once

#include <iostream>
#include <limits>
#include <fstream>
#include <string>
#include <cstring>
#include <zlib.h>
#include <vector>
#include <openssl/sha.h>
#include <sstream>

using byte = unsigned char;

uint32_t read_big_endian32(const byte* data);
uint32_t read_big_endian16(const byte* data);

bool write_object(const std::vector<byte>& objectData, std::string& hash);

int read_file(const std::string& path, std::vector<byte>& data);
int compressZlib(const std::vector<byte>& source, std::vector<byte> &destination);
int decodeZlib(const std::vector<byte>& compressed, std::vector<byte>& decompressed);
int decompressObject(const std::string& path, std::vector<byte>& decompressedData);

void computeSha1Digest(const std::vector<byte>& rdata, std::vector<byte>& digest);