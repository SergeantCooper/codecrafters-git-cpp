#pragma once

#include <iostream>
#include <limits>
#include <fstream>
#include <string>
#include <cstring>
#include <zlib.h>
#include <vector>
#include <openssl/sha.h>

int compressZlib(std::vector<unsigned char>& source, std::vector<unsigned char> &destination);
void decodeZlib(std::vector<unsigned char>& compressed, std::vector<unsigned char>& decompressed);
void decompressObject(std::string& path, std::vector<unsigned char>& decompressedData);
void computeSha1Digest(std::vector<unsigned char>& rdata, std::vector<unsigned char>& digest);