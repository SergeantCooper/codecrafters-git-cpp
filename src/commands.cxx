#include "commands.hxx"
#include <filesystem>
#include <iostream>
#include <fstream>

constexpr const char* GIT_AUTHOR_EMAIL="author@example.com";
constexpr const char* GIT_AUTHOR_NAME="Author Name";
constexpr const char* GIT_COMMITTER_EMAIL="committer@example.com";
constexpr const char* GIT_COMMITTER_NAME="Committer Name";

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
    return readObject(hash, content);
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
    return readTree(hash, entries);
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

bool commit_tree(const std::string &treeHash, const std::string &parentHash, const std::string &message, std::string &hash)
{

    int64_t timestamp = get_current_timestamp();
    std::string timezone = get_timezone_offset();

    std::string commit_content = std::format(
        "tree {}\n"
        "parent {}\n"
        "author {} <{}> {} {}\n"
        "committer {} <{}> {} {}\n"
        "\n"
        "{}\n",
        treeHash,
        parentHash,
        GIT_AUTHOR_NAME,
        GIT_AUTHOR_EMAIL,
        timestamp,
        timezone,
        GIT_COMMITTER_NAME,
        GIT_COMMITTER_EMAIL,
        timestamp,
        timezone,
        message
    );

    std::string commitHeader = "commit " + std::to_string(commit_content.size());

    std::vector<byte> commitData(commitHeader.begin(), commitHeader.end());
    commitData.push_back(0);
    commitData.reserve(commitData.size() + commit_content.size());
    commitData.insert(commitData.end(), commit_content.begin(), commit_content.end());
    if(!write_object(commitData, hash))
        return false;

    return true;
}

bool clone_url(const std::string &url, const std::string& dirName)
{

    std::error_code ec;
    std::filesystem::create_directory(dirName);
    if (ec && ec.value() != EEXIST)
    {
        std::cerr << "Failed to create hash directory.\n";
        return false;
    }
    std::filesystem::current_path(dirName);

    if(!git_init())
    {
        std::cerr << "failed to initialize dir" << std::endl;
        return false;
    }

    std::vector<byte> packfiledata;
    std::string headCommitHash;
    if(!get_packfile(url, packfiledata, headCommitHash))
    {
        std::cerr << "failed to fetch packfile" << std::endl;
        return false;
    }

    if(std::string(reinterpret_cast<char*>(packfiledata.data()), 4) != "PACK")\
    {
        std::cerr << "packfile corrupt" << std::endl;
        return false;
    }

    // uint32_t version = read_big_endian32(packfiledata.data() + 4);
    // uint32_t numObjects = read_big_endian32(packfiledata.data() + 8);
    std::vector<Object> looseObjects, deltaObjects;

    if(!parsePackfileObjects(packfiledata.data() + 12, packfiledata.size() - 32, looseObjects, deltaObjects))
    {
        std::cerr << "packfile parse failed" << std::endl;
        return false;
    }

    createLooseObjects(looseObjects);
    createDeltaObjects(deltaObjects);

    checkoutCommit(headCommitHash);

    return true;
}
