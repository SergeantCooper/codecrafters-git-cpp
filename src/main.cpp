#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>
#include <cstring>
#include <zlib.h>
#include <vector>
#include <openssl/sha.h>

int compressZlib(std::vector<unsigned char>& source, std::vector<unsigned char> &destination) {
    unsigned long source_length = source.size();
    uLongf destination_length = compressBound(source_length);

    destination.resize(destination_length);

    Bytef *source_data = (Bytef *) source.data();
    int return_value = compress((Bytef *) destination.data(), &destination_length, source_data, source_length);
    return return_value;
}

void decodeZlib(std::vector<unsigned char>& compressed, std::vector<unsigned char>& decompressed)
{
    if (compressed.empty()) {
        return;
    }

    if (compressed.size() > static_cast<size_t>(std::numeric_limits<uInt>::max())) {
        throw std::runtime_error("Compressed data too large for zlib API limits.");
    }

    // Initialize inflate stream
    z_stream strm{};
    strm.next_in = const_cast<Bytef*>(compressed.data());
    strm.avail_in = static_cast<uInt>(compressed.size());

    // 15 is default window bits; +32 enables zlib/gzip auto-detection
    int ret = inflateInit2(&strm, 15 + 32);
    if (ret != Z_OK) {
        throw std::runtime_error("inflateInit2 failed with code: " + std::to_string(ret));
    }

    decompressed.reserve(compressed.size() * 2); // heuristic to reduce reallocations

    const size_t CHUNK = 262144; // 256 KiB
    std::vector<unsigned char> outBuf(CHUNK);

    do {
        strm.next_out = outBuf.data();
        strm.avail_out = static_cast<uInt>(outBuf.size());

        ret = inflate(&strm, Z_NO_FLUSH);

        if (ret != Z_OK && ret != Z_STREAM_END) {
            std::string msg = "inflate failed";
            if (strm.msg) msg += std::string(": ") + strm.msg;
            inflateEnd(&strm);
            throw std::runtime_error(msg);
        }

        size_t produced = outBuf.size() - strm.avail_out;
        decompressed.insert(
            decompressed.end(),
            reinterpret_cast<char*>(outBuf.data()),
            reinterpret_cast<char*>(outBuf.data()) + produced
        );
    } while (ret != Z_STREAM_END);

    inflateEnd(&strm);
}

int computeSha1Digest(std::vector<unsigned char>& rdata, std::vector<unsigned char>& digest)
{
    digest.resize(SHA_DIGEST_LENGTH);
    SHA1(rdata.data(), rdata.size(), digest.data());
}

int main(int argc, char *argv[])
{
    // Flush after every std::cout / std::cerr
    std::cout << std::unitbuf;
    std::cerr << std::unitbuf;

    // You can use print statements as follows for debugging, they'll be visible when running tests.
    std::cerr << "Logs from your program will appear here!\n";

    // Uncomment this block to pass the first stage
    
    if (argc < 2) {
        std::cerr << "No command provided.\n";
        return EXIT_FAILURE;
    }
    
    std::string command = argv[1];
    
    if (command == "init") {
        try {
            std::filesystem::create_directory(".git");
            std::filesystem::create_directory(".git/objects");
            std::filesystem::create_directory(".git/refs");
    
            std::ofstream headFile(".git/HEAD");
            if (headFile.is_open()) {
                headFile << "ref: refs/heads/main\n";
                headFile.close();
            } else {
                std::cerr << "Failed to create .git/HEAD file.\n";
                return EXIT_FAILURE;
            }
    
            std::cout << "Initialized git directory\n";
        } catch (const std::filesystem::filesystem_error& e) {
            std::cerr << e.what() << '\n';
            return EXIT_FAILURE;
        }
    } 
    else if(command == "cat-file")
    {
        if(argc < 4)
        {
            std::cerr << "Incomplete Command.\n";
            return EXIT_FAILURE;
        }

        if(strcmp(argv[2],  "-p") == 0)
        {
            std::string hash = argv[3];
            std::string objectPath = ".git/objects/" + hash.substr(0, 2) + "/" + hash.substr(2);

            std::ifstream objectFile(objectPath, std::ios::binary | std::ios::ate);
            size_t fileSize = objectFile.tellg();
            objectFile.seekg(0, std::ios::beg);

            std::vector<unsigned char> compressedData;
            compressedData.resize(fileSize);

            objectFile.read(reinterpret_cast<char*>(compressedData.data()), fileSize);

            std::vector<unsigned char> decompressedData;
            
            decodeZlib(compressedData, decompressedData);

            std::string type;
            std::string size;
            std::string data;

            data.resize(decompressedData.size());

            bool foundType = false;
            bool foundSize = false;

            for(int i = 0; i < decompressedData.size(); i++)
            {
                if(!foundType && decompressedData[i] == ' ')
                {
                    foundType = true;
                    continue;
                }

                if(decompressedData[i] == '\0')
                {
                    foundSize = true;
                    continue;
                }

                if(!foundType)
                {
                    type += decompressedData[i];
                }
                else if(!foundSize)
                {
                    size += decompressedData[i];
                }
                else
                {
                    data += decompressedData[i];
                }
            }

            std::cout << data;
        }
        else {
            std::cerr << "Failed to open the object file.\n";
            return EXIT_FAILURE;
        }

    }
    else if(command == "hash-object"){
        if(argc < 4)
        {
            std::cerr << "Incomplete Command.\n";
            return EXIT_FAILURE;
        }

        if(strcmp(argv[2],  "-w") == 0)
        {
            std::ifstream dataFile({argv[3]}, std::ios::binary | std::ios::ate);

            size_t fileSize = dataFile.tellg();
            dataFile.seekg(0, std::ios::beg);

            std::string objectHeader;
            objectHeader += "blob ";
            objectHeader += std::to_string(fileSize);

            std::vector<unsigned char> objectData;
            
            for (size_t i = 0; i < objectHeader.size(); i++)
            {
                objectData.push_back(objectHeader[i]);
            }

            objectData.push_back(0);
            
            objectData.resize(objectData.size() + fileSize + 1);
            dataFile.read(reinterpret_cast<char*>(objectData.data()) + objectHeader.size(), fileSize);

            std::vector<unsigned char> objectHash;
            computeSha1Digest(objectData, objectHash);

            std::ostringstream oss;
            for (unsigned char byte : objectHash) {
                oss << std::hex << std::setw(2) << std::setfill('0') << (int)byte;
            }
            std::string hexStr = oss.str();
            std::filesystem::create_directory(".git/objects/" + hexStr.substr(0, 2));

            std::ofstream objectFile(".git/objects/" + hexStr.substr(0, 2) + "/" + hexStr.substr(2), std::ios::binary);

            std::vector<unsigned char> compressedData;
            compressZlib(objectData, compressedData);

            objectFile.write(reinterpret_cast<char*> (compressedData.data()), compressedData.size());
        }
        else {
            std::cerr << "Failed to write the object file.\n";
            return EXIT_FAILURE;
        }
    }

    else {
        std::cerr << "Unknown command " << command << '\n';
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
