#include "commands.hxx"

bool read_index(std::vector<IndexEntry>& entries)
{
    std::vector<byte> indexData;
    int ret = read_file(indexPath, indexData);
    if(!ret)
    {
        std::cerr << "Failed to read index file.";
        return false;
    }

    auto hashItr = indexData.end() - 20 + 1;
    std::vector<byte> indexDigest(hashItr, indexData.end());
    std::vector<byte> computedDigest;
    computeSha1Digest({indexData.begin(), hashItr}, computedDigest);
    if(indexDigest != computedDigest)
    {
        std::cerr << "invalid index checksum\n";
        return false;
    }

    std::string signature(reinterpret_cast<char*>(indexData.data()), 4);
    if(signature != indexSignature)
    {
        std::cerr << "invalid index signature\n";
        return false;
    }

    uint32_t version = read_big_endian32(indexData.data() + 4);
    uint32_t num_entries = read_big_endian32(indexData.data() + 8);

    if(version != 2)
    {
        std::cerr << "unknown index version";
        return false;
    }

    return true;
}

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

bool cat_file(const std::string& hash, std::vector<byte>& content)
{
    std::string objectPath = ".git/objects/" + hash.substr(0, 2) + "/" + hash.substr(2);

    std::vector<byte> decompressedData;

    int ret = decompressObject(objectPath, decompressedData);
    if(!ret)
    {
        std::cerr << "Failed to decompress object.\n";
        return false;
    }

    size_t i = 0;
    while (i < decompressedData.size() && decompressedData[i] != '\0') {
        i++;
    }
    i++;

    content = std::move(std::vector<byte>(decompressedData.begin() + i, decompressedData.end()));

    return true;
}

bool hash_object(const std::string& path, std::string& hash)
{
    std::vector<byte> objectData;
    int ret = read_file(path, objectData);
    if(!ret)
    {
        std::cerr << "Failed to read file.\n";
        return false;
    }

    std::string headerData;
    headerData += "blob ";
    headerData += std::to_string(objectData.size());

    std::vector<byte> objectHeader(headerData.begin(), headerData.end());
    objectHeader.push_back('\0');

    objectData.reserve(objectData.size() + objectHeader.size());
    objectData.insert(objectData.begin(), objectHeader.begin(), objectHeader.end());

    ret = write_object(objectData, hash);
    if(!ret) return false;

    return true;
}

bool ls_tree(const std::string& hash, std::vector<TreeEntry>& entries)
{
    std::string treePath(".git/objects/" + hash.substr(0, 2) + "/" + hash.substr(2));

    std::vector<byte> decompressedData;

    int ret = decompressObject(treePath, decompressedData);
    if(!ret)
    {
        std::cerr << "Failed to decompress object.\n";
        return false;
    }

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
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)(byte)decompressedData[i];
        }
        hash = oss.str();

        TreeEntry entry;
        entry.mode = std::move(mode);
        entry.name = std::move(filename);
        entry.hash = std::move(hash);
        entries.push_back(entry);
    }

    return true;
}

bool hashTree(const std::string& path, std::string& hash)
{
    std::vector<TreeEntry> treeEntries;

    uint32_t contentSize = 0;

    for (const auto& file : std::filesystem::directory_iterator(path)) {
        TreeEntry treeEntry;

        std::filesystem::path filePath = file.path();
        std::string fileName = filePath.filename();

        treeEntry.name = fileName;

        if(fileName.find(".git") != std::string::npos)
            continue;
        
        if(file.is_directory())
        {
            treeEntry.mode = "40000";
            std::string dirHash;
            bool ret = hashTree(filePath.string(), dirHash);
            if(!ret) return false;
            treeEntry.hash = dirHash;
        }
        else
        {
            if (file.is_regular_file())
            {
                auto perms = std::filesystem::status(file).permissions();
                bool is_executable = (perms &  std::filesystem::perms::owner_exec) !=  std::filesystem::perms::none;

                if (is_executable)
                    treeEntry.mode = "100755"; // executable file
                else
                    treeEntry.mode = "100644"; // normal file
            }
            else if (file.is_symlink())
            {
                treeEntry.mode = "120000";
            }

            std::string fileHash;
            bool success = hash_object(filePath.string(), fileHash);
            if(!success) return false;
            treeEntry.hash = fileHash;
        }
        treeEntries.push_back(treeEntry);

        contentSize += treeEntry.mode.size() + 1 + treeEntry.name.size() + 1 + 20; // mode + space + name + null + hash
    }

    std::sort(treeEntries.begin(), treeEntries.end(), 
        [](const TreeEntry& a, const TreeEntry& b) {
            std::string aName = a.name;
            std::string bName = b.name;
            if (a.mode == "40000") aName += '/';
            if (b.mode == "40000") bName += '/';
            return aName < bName;
        });

    std::string headerData("tree ");
    headerData += std::to_string(contentSize);

    std::vector<byte> treeObjectData(headerData.begin(), headerData.end());
    treeObjectData.push_back('\0');

    treeObjectData.reserve(treeObjectData.size() + contentSize);

    for(const TreeEntry& entry : treeEntries)
    {
        const std::string& mode = entry.mode;
        const std::string& name = entry.name;
        const std::string& hash = entry.hash;

        treeObjectData.insert(treeObjectData.end(),  mode.begin(), mode.end());
        treeObjectData.push_back(' ');
        treeObjectData.insert(treeObjectData.end(), name.begin(), name.end());
        treeObjectData.push_back('\0');

        std::vector<byte> bytes;
        bytes.reserve(hash.size() / 2);

        for (size_t i = 0; i < hash.size(); i += 2)
        {
            bytes.push_back(static_cast<byte>(
                std::stoi(hash.substr(i, 2), nullptr, 16)));
        }

        treeObjectData.insert(treeObjectData.end(), bytes.begin(), bytes.end());
    }

    bool ret = write_object(treeObjectData, hash);
    if(!ret) return false;

    return true;
}

bool write_tree(std::string& hash)
{
    // std::vector<IndexEntry> entries;
    // bool ret = read_index(entries);
    bool ret = hashTree(".", hash);
    if(!ret) return false;

    return true;
}
