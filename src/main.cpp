#include <iostream>
#include <filesystem>
#include <fstream>
#include <string>
#include <cstring>
#include <zlib.h>
#include <vector>
#include <string>

void decodeZlib(std::string& path, std::vector<char>& rData)
{
    // Open compressed file
    std::ifstream file(path, std::ios::binary);
    if (!file) {
        throw std::runtime_error("Failed to open file: " + path);
    }

    // Read entire file into memory
    std::vector<unsigned char> compressed(
        (std::istreambuf_iterator<char>(file)),
        std::istreambuf_iterator<char>());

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

    rData.reserve(compressed.size() * 2); // heuristic to reduce reallocations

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
        rData.insert(
            rData.end(),
            reinterpret_cast<char*>(outBuf.data()),
            reinterpret_cast<char*>(outBuf.data()) + produced
        );
    } while (ret != Z_STREAM_END);

    inflateEnd(&strm);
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

            std::vector<char> objectData;
            decodeZlib(objectPath, objectData);

            std::string type;
            std::string sizeInString;
            std::string data;

            data.reserve(objectData.size());

            bool foundType = false;

            size_t spaceIndex = SIZE_MAX;
            size_t nullIndex = SIZE_MAX;

            for(int i = 0; i < objectData.size(); i++)
            {
                if(!foundType && objectData[i] == ' ')
                {
                    foundType = true;
                    spaceIndex = i;
                    continue;
                }

                if(objectData[i] == '\0')
                {
                    nullIndex = i;
                    break;
                }
            }
            
            type.reserve(spaceIndex + 1);
            sizeInString.reserve(nullIndex - spaceIndex);
            data.reserve(objectData.size() - nullIndex);


            std::memcpy(type.data(), objectData.data(), spaceIndex);
            std::cout << type;
        }
        else {
            std::cerr << "Failed to open the object file.\n";
            return EXIT_FAILURE;
        }

    }
    else {
        std::cerr << "Unknown command " << command << '\n';
        return EXIT_FAILURE;
    }
    
    return EXIT_SUCCESS;
}
