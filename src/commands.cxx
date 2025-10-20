#include "commands.hxx"

bool git_init()
{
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
            return false;
        }

        std::cout << "Initialized git directory\n";
    } catch (const std::filesystem::filesystem_error& e) {
        std::cerr << e.what() << '\n';
        return false;
    }

    return true;
}

bool cat_file(int argc, char *argv[])
{
    if(argc < 4)
    {
        std::cerr << "Incomplete Command.\n";
        return false;
    }

    if(strcmp(argv[2],  "-p") == 0)
    {
        std::string hash = argv[argc-1];
        std::string objectPath = ".git/objects/" + hash.substr(0, 2) + "/" + hash.substr(2);

        std::vector<unsigned char> decompressedData;

        decompressObject(objectPath, decompressedData);

        size_t i = 0;
        while (i < decompressedData.size() && decompressedData[i] != '\0') {
            i++;
        }
        i++;

        std::vector<unsigned char> content(decompressedData.begin() + i, decompressedData.end());
        std::cout << content.data();
    }
    else {
        std::cerr << "Wrong arguments.\n";
        return false;
    }

    return true;
}

bool hash_object(int argc, char *argv[])
{
    if(argc < 4)
    {
        std::cerr << "Incomplete Command.\n";
        return false;
    }

    if(strcmp(argv[2],  "-w") == 0)
    {
        std::ifstream dataFile(argv[argc-1], std::ios::binary | std::ios::ate);

        size_t fileSize = dataFile.tellg();
        dataFile.seekg(0, std::ios::beg);

        std::string objectHeader;
        objectHeader += "blob ";
        objectHeader += std::to_string(fileSize);

        std::vector<unsigned char> objectData(objectHeader.begin(), objectHeader.end());

        objectData.push_back('\0');

        objectData.resize(objectData.size() + fileSize);
        dataFile.read(reinterpret_cast<char*>(objectData.data() + objectHeader.size() + 1), fileSize);

        std::vector<unsigned char> objectHash;
        computeSha1Digest(objectData, objectHash);

        std::ostringstream oss;
        for (unsigned char byte : objectHash) {
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)byte;
        }
        std::string hexStr = oss.str();
        std::filesystem::create_directory(".git/objects/" + hexStr.substr(0, 2));

        std::string objectPath(".git/objects/" + hexStr.substr(0, 2) + "/" + hexStr.substr(2));

        std::ofstream objectFile(objectPath, std::ios::binary);

        if(objectFile.is_open())
        {
            std::vector<unsigned char> compressedData;
            compressZlib(objectData, compressedData);

            objectFile.write(reinterpret_cast<char*> (compressedData.data()), compressedData.size());

            std::cout << hexStr;
        }
        else
        {
            std::cerr << "Failed to create hash file.\n";
            return false;
        }
    }
    else {
        std::cerr << "Wrong arguments.\n";
        return false;
    }
    return true;
}

bool ls_tree(int argc, char *argv[])
{
    if(argc < 3)
    {
        std::cerr << "Incomplete Command.\n";
        return false;
    }

    std::string hash(argv[argc-1]);
    std::string treePath(".git/objects/" + hash.substr(0, 2) + "/" + hash.substr(2));

    std::vector<unsigned char> decompressedData;

    decompressObject(treePath, decompressedData);

    std::vector<TreeEntry> entries;
    size_t i = 0;

    // Skip header
    while (i < decompressedData.size() && decompressedData[i] != '\0') i++;
    i++;

    while (i < decompressedData.size()) {

        // Mode
        std::string mode;
        while (i < decompressedData.size() && decompressedData[i] != ' ') 
            mode += decompressedData[i++];
        i++; // Skip space
        
        // Name
        std::string filename;
        while (i < decompressedData.size() && decompressedData[i] != '\0') 
            filename += decompressedData[i++];
        i++; // Skip null
        
        // Hash (20 bytes -> 40 hex chars)
        std::string hash;
        std::ostringstream oss;
        for (int j = 0; j < 20 && i < decompressedData.size(); j++, i++)
        {
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)(unsigned char)decompressedData[i];
        }
        hash = oss.str();

        TreeEntry entry;
        entry.mode = std::stoi(mode);
        entry.name = std::move(filename);
        entry.hash = std::move(hash);
        entries.push_back(entry);
    }

    if (std::string(argv[2]) == "--name-only")
    {
        for (const auto &entry : entries)
        {
            std::cout << entry.name << '\n';
        }
    }
    else {
        std::cerr << "Wrong arguments.\n";
        return false;
    }

    return true;
}
