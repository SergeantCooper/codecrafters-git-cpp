#include "helper.hxx"
#include <cstring>
#include <iomanip>
#include <filesystem>
#include <iostream>
#include <fstream>
#include <curl/curl.h>
#include <regex>

uint32_t read_big_endian32(const byte* data)
{
    return (data[0] << 24 | data[1] << 16 | data[2] << 8 | data[3]);
}

uint32_t read_big_endian16(const byte* data)
{
    return (data[0] << 8 | data[1]);
}

bool write_object(const std::vector<byte> &objectData, std::string &hash)
{
    std::vector<byte> objectHash;
    computeSha1Digest(objectData, objectHash);

    std::ostringstream oss;
    for (byte byte : objectHash) {
        oss << std::hex << std::setw(2) << std::setfill('0') << (int)byte;
    }
    hash = oss.str();

    std::error_code ec;
    std::filesystem::create_directory(".git/objects/" + hash.substr(0, 2), ec);
    if (ec && ec.value() != EEXIST)
    {
        std::cerr << "Failed to create hash directory.\n";
        return false;
    }

    std::string objectPath(".git/objects/" + hash.substr(0, 2) + "/" + hash.substr(2));

    std::ofstream objectFile(objectPath, std::ios::binary);
    if(objectFile.is_open())
    {
        std::vector<byte> compressedData;
        int ret = compressZlib(objectData, compressedData);
        if(ret != Z_OK)
        {
            std::cerr << "Failed to compress the object.\n";
            return false;
        }

        objectFile.write(reinterpret_cast<char*> (compressedData.data()), compressedData.size());
    }
    else
    {
        std::cerr << "Failed to create object file." << std::endl;
        return false;
    }

    return true;
}

int read_file(const std::string &path, std::vector<byte>& data)
{

    std::ifstream file(path, std::ios::binary | std::ios::ate);

    if(!file.is_open()){
        return 0;
    }

    size_t fileSize = file.tellg();
    file.seekg(0, std::ios::beg);
    data.resize(fileSize);
    file.read(reinterpret_cast<char*>(data.data()), fileSize);

    return 1;
}

int compressZlib(const std::vector<byte> &source, std::vector<byte> &destination)
{
    unsigned long source_length = source.size();
    uLongf destination_length = compressBound(source_length);

    destination.resize(destination_length);

    const Bytef *source_data = source.data();
    int return_value = compress(destination.data(), &destination_length, source_data, source_length);
    destination.resize(destination_length);
    return return_value;
}

int decompressZlib(const std::vector<byte>& compressed, std::vector<byte>& decompressed)
{
    return decompressZlib(compressed.data(), compressed.size(), decompressed);
}

int decompressZlib(const byte *compressed, size_t dataLen, std::vector<byte> &decompressed, const size_t decompressedSize, size_t *bytesUsed)
{
    if (dataLen > static_cast<size_t>(std::numeric_limits<uInt>::max())) {
        return Z_BUF_ERROR;
    }

    // Initialize inflate stream
    z_stream strm{};
    strm.next_in = const_cast<Bytef*>(compressed);
    strm.avail_in = static_cast<uInt>(dataLen);

    int ret = inflateInit2(&strm, 15);
    if (ret != Z_OK) {
        return ret;
    }

    if(decompressedSize != 0)
        decompressed.reserve(decompressedSize);
    else
        decompressed.reserve(dataLen * 2);

    const size_t CHUNK = 262144; // 256 KiB
    std::vector<byte> outBuf(CHUNK);

    do {
        strm.next_out = outBuf.data();
        strm.avail_out = static_cast<uInt>(outBuf.size());

        ret = inflate(&strm, Z_NO_FLUSH);

        if (ret != Z_OK && ret != Z_STREAM_END) {
            inflateEnd(&strm);
            return ret;
        }

        size_t produced = outBuf.size() - strm.avail_out;
        decompressed.insert(decompressed.end(), outBuf.data(), outBuf.data() + produced);

    } while (ret != Z_STREAM_END);

    inflateEnd(&strm);

    if(bytesUsed != nullptr)
    {
        *bytesUsed = strm.total_in;
    }

    return Z_OK;
}

int decompressObject(const std::string& path, std::vector<byte>& decompressedData)
{
    std::vector<byte> compressedData;
    int success = read_file(path, compressedData);
    if(!success) return 0;
    success = decompressZlib(compressedData, decompressedData);
    if(success != Z_OK) return 0;
    return 1;
}

void computeSha1Digest(const std::vector<byte>& rdata, std::vector<byte>& digest)
{
    digest.resize(SHA_DIGEST_LENGTH);
    SHA1(rdata.data(), rdata.size(), digest.data());
}

// Get current Unix timestamp in seconds
int64_t get_current_timestamp() {
    auto now = std::chrono::system_clock::now();
    auto duration = now.time_since_epoch();
    return std::chrono::duration_cast<std::chrono::seconds>(duration).count();
}

// Get timezone offset as a string like "+0530" or "-0800"
std::string get_timezone_offset() {
    std::time_t now = std::time(nullptr);
    std::tm local_tm = *std::localtime(&now);
    std::tm utc_tm = *std::gmtime(&now);
    
    // Calculate offset in seconds
    std::time_t local_time = std::mktime(&local_tm);
    std::time_t utc_time = std::mktime(&utc_tm);
    int offset_seconds = static_cast<int>(std::difftime(local_time, utc_time));
    
    // Convert to hours and minutes
    int offset_hours = offset_seconds / 3600;
    int offset_minutes = (std::abs(offset_seconds) % 3600) / 60;
    
    // Format as +HHMM or -HHMM
    std::ostringstream oss;
    oss << (offset_seconds >= 0 ? "+" : "-")
        << std::setfill('0') << std::setw(2) << std::abs(offset_hours)
        << std::setfill('0') << std::setw(2) << offset_minutes;
    
    return oss.str();
}

static size_t write_http_response(void *ptr, size_t size, size_t nmemb, std::string* data)
{
    size_t totalSize = size * nmemb;
    data->append((char*)ptr, totalSize);
    return totalSize;
}

bool get_packfile(const std::string &url, std::vector<byte> &packfile, std::string& headCommit)
{
    CURL* curl = curl_easy_init();
    if(!curl)
        return false;

    std::string service_name = "git-upload-pack";
    std::string ref_discovery_url = url + "/info/refs?service=" + service_name;

    curl_easy_setopt(curl, CURLOPT_URL, ref_discovery_url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 1L);

    std::string response;
    std::string response_header;

    curl_easy_setopt(curl, CURLOPT_WRITEFUNCTION, write_http_response);

    curl_easy_setopt(curl, CURLOPT_WRITEDATA, &response);
    curl_easy_setopt(curl, CURLOPT_HEADERDATA, &response_header);

    curl_easy_perform(curl);

    long response_code;
    CURLcode res = curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);

    if (res != CURLE_OK) {
        std::cerr << "Failed to get HTTP response code: " << curl_easy_strerror(res) << std::endl;
        return false;
    }

    if (response_code != 200 && response_code != 304)
        return false;


    std::string prefix = response.substr(0, 5);
    std::regex header_regex("^[0-9a-f]{4}#");
    if(!std::regex_match(prefix, header_regex))
        return false;

    if(response.substr(0, response.find('\n')).find("# service=" + service_name) == std::string::npos)
        return false;

    size_t newlinePos = response.find('\n');
    if (newlinePos == std::string::npos)
        return false;

    size_t firstMagic = response.find("0000", newlinePos + 1);
    size_t lastMagic  = response.rfind("0000");

    if (firstMagic == std::string::npos || lastMagic == std::string::npos || lastMagic <= firstMagic)
        return false;

    if (response.compare(response.size() - 4, 4, "0000") != 0)
        return false;

    std::string refs = response.substr(firstMagic + 4, lastMagic - (firstMagic + 4));

    std::vector<std::string> ref_lines;
    std::stringstream ss(refs);
    std::string tempLine;
    while(std::getline(ss,tempLine, '\n'))
    {
        ref_lines.emplace_back(tempLine);
    }

    if(ref_lines.empty())
        return false;

    std::string& head = ref_lines[0];
    std::string headHash = head.substr(0, head.find(' '));

    if(headHash.size() != 44)
        return false;

    headHash = headHash.substr(headHash.size() - 40);

    std::string packfile_url = url + "/" + service_name;

    response.clear();
    response_header.clear();

    curl_easy_setopt(curl, CURLOPT_URL, packfile_url.c_str());
    curl_easy_setopt(curl, CURLOPT_HTTPGET, 0L);
    curl_easy_setopt(curl, CURLOPT_POST, 1L);

    curl_slist *headers = nullptr;
    headers = curl_slist_append(headers, "Content-Type: application/x-git-upload-pack-request");
    curl_easy_setopt(curl, CURLOPT_HTTPHEADER, headers);

    std::string post_data = "0032want " + headHash + "\n00000009done\n";
    curl_easy_setopt(curl, CURLOPT_POSTFIELDS, post_data.c_str());
    curl_easy_setopt(curl, CURLOPT_POSTFIELDSIZE, post_data.size());

    curl_easy_perform(curl);

    res = curl_easy_getinfo(curl, CURLINFO_RESPONSE_CODE, &response_code);

    if (res != CURLE_OK) {
        std::cerr << "Failed to get HTTP response code: " << curl_easy_strerror(res) << std::endl;
        return false;
    }

    if (response_code != 200)
        return false;

    curl_slist_free_all(headers);
    curl_easy_cleanup(curl);

    if(response.substr(0, 8) != "0008NAK\n")
        return false;

    packfile = std::move(std::vector<byte>(response.begin() + 8, response.end()));
    headCommit = std::move(headHash);
    return true;
}

bool parsePackfileObjects(const byte* objectsData, const size_t dataLen, std::vector<Object>& looseObjects, std::vector<Object>& deltaObjects)
{
    size_t i = 0;
    while(i < dataLen)
    {
        Object object;
        byte c = objectsData[i++];
        size_t type = (c >> 4) & 7;
        size_t size = c & 0x0F;
        int shift = 4;

        while (c & 0x80) {
            c = objectsData[i++];
            size |= (size_t)(c & 0x7F) << shift;
            shift += 7;
        }

        object.header.type = static_cast<ObjectType>(type);

        if (object.header.type == REF_DELTA) {
            std::vector<byte> baseRef(20);
            std::memcpy(baseRef.data(), &objectsData[i], 20);
            object.header.data = std::move(baseRef);
            i += 20;
        }

        size_t bytesUsed = 0;
        std::vector<byte> decompressed;
        int ret = decompressZlib(objectsData + i, dataLen, decompressed, size, &bytesUsed);
        if(ret != Z_OK)
        {
            std::cerr << "Failed to decompress packfile" << std::endl;
            return false;
        }

        i += bytesUsed;

        object.data = std::move(decompressed);

        if (object.header.type == REF_DELTA)
            deltaObjects.push_back(std::move(object));
        else
            looseObjects.push_back(std::move(object));
    }

    return true;
}


bool createLooseObjects(const std::vector<Object>& objects)
{
    for(const auto& object : objects)
    {
        std::string header;

        switch (object.header.type)
        {
        case COMMIT:
        {
            header = "commit " + std::to_string(object.data.size());
            break;
        }
        case TREE:
        {
            header = "tree " + std::to_string(object.data.size());
            break;
        }
        case BLOB:
        {
            header = "blob " + std::to_string(object.data.size());
            break;
        }
        default:
            break;
        }

        std::vector<byte> objectData(header.begin(), header.end());
        objectData.push_back(0);
        objectData.reserve(objectData.size() + object.data.size());
        objectData.insert(objectData.end(), object.data.begin(), object.data.end());
        std::string hash;
        write_object(objectData, hash);
    }

    return true;
}

bool createDeltaObjects(const std::vector<Object> &objects)
{
    for(const auto& object: objects)
    {
        std::vector<byte> baseData;
        std::string hash;
        std::ostringstream oss;
        for (int j = 0; j < 20; j++)
        {
            oss << std::hex << std::setw(2) << std::setfill('0') << (int)(byte)object.header.data[j];
        }
        hash = oss.str();
        readObject(hash, baseData, true);

        const std::vector<byte>& deltaData = object.data;
        std::vector<byte> targetData;

        size_t sourceSize = 0;
        size_t targetSize = 0;

        size_t startOffset = 0;

        size_t pos = 0;
        {
            byte c = deltaData[pos++];
            sourceSize = c & 0x7F;
            int shift = 7;

            while (c & 0x80) {
                c = deltaData[pos++];
                sourceSize |= (size_t)(c & 0x7F) << shift;
                shift += 7;
            }
            startOffset = baseData.size() - sourceSize;
        }

        {
            byte c = deltaData[pos++];
            targetSize = c & 0x7F;
            int shift = 7;

            while (c & 0x80) {
                c = deltaData[pos++];
                targetSize |= (size_t)(c & 0x7F) << shift;
                shift += 7;
            }

            size_t i = 0;
            while (i < baseData.size() && baseData[i] != '\0') {
                i++;
            }

            std::string objectType(reinterpret_cast<char*>(baseData.data()), i);
            objectType = objectType.substr(0, objectType.find(' '));
            std::string header = objectType + " " + std::to_string(targetData.size());
            std::vector<byte> objectHeader(header.begin(), header.end());
            objectHeader.push_back(0);

            targetData.reserve(objectHeader.size() + targetSize);
            targetData.insert(targetData.begin(), objectHeader.begin(), objectHeader.end());
        }


        while (pos < deltaData.size()) {
            byte cmd = deltaData[pos++];

            if (cmd & 0x80) {
                // COPY command
                size_t offset = 0;
                size_t size = 0;

                if (cmd & 0x01) offset |= deltaData[pos++];
                if (cmd & 0x02) offset |= ((size_t)deltaData[pos++]) << 8;
                if (cmd & 0x04) offset |= ((size_t)deltaData[pos++]) << 16;
                if (cmd & 0x08) offset |= ((size_t)deltaData[pos++]) << 24;

                if (cmd & 0x10) size |= deltaData[pos++];
                if (cmd & 0x20) size |= ((size_t)deltaData[pos++]) << 8;
                if (cmd & 0x40) size |= ((size_t)deltaData[pos++]) << 16;

                if (size == 0) size = 0x10000; // default size

                offset += startOffset;

                // safety check
                if (offset + size > baseData.size()) {
                    std::cerr << "Invalid COPY command (offset + size > base length)" << std::endl;
                    return false;
                }

                // copy from source/baseData
                targetData.insert(targetData.end(),
                                  baseData.begin() + offset,
                                  baseData.begin() + offset + size);
            }
            else if (cmd != 0) {
                // INSERT command
                if (pos + cmd > deltaData.size()) {
                    std::cerr << "Invalid INSERT command (not enough data)" << std::endl;
                    return false;
                }

                targetData.insert(targetData.end(),
                                  deltaData.begin() + pos,
                                  deltaData.begin() + pos + cmd);
                pos += cmd;
            }
            else {
                // cmd == 0 → invalid instruction
                std::cerr << "Invalid delta opcode 0" << std::endl;
                return false;
            }
        }

        std::string targetHash;
        write_object(targetData, targetHash);
    }
    return true;
}

static bool populateDirectory(const std::string& treeHash, const std::string& path)
{
    std::vector<TreeEntry> treeEntries;
    readTree(treeHash, treeEntries);

    for(const auto& entry: treeEntries)
    {
        std::string filePath = path + "/" + entry.name;
        if(entry.mode.find("40000") != std::string::npos)
        {
            std::error_code ec;
            std::filesystem::create_directory(filePath);
            if (ec && ec.value() != EEXIST)
            {
                std::cerr << "Failed to create hash directory.\n";
                return false;
            }
            populateDirectory(entry.hash, filePath);
        }
        else
        {
            std::ofstream file(filePath);
            std::vector<byte> fileData;
            readObject(entry.hash, fileData);
            file.write(reinterpret_cast<char*>(fileData.data()), fileData.size());
        }
    }
    return true;
}

bool checkoutCommit(const std::string &commitHash)
{
    std::vector<byte> commitData;
    readObject(commitHash, commitData);
    std::string commitStr(commitData.begin(), commitData.end());

    std::string treeLine = commitStr.substr(0, commitStr.find('\n'));
    std::string treeHash = treeLine.substr(treeLine.size() - 40);
    populateDirectory(treeHash, ".");
    return true;
}

bool readTree(const std::string &hash, std::vector<TreeEntry> &entries)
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
    while (i < decompressedData.size() && decompressedData[i] != '\0') i++;
    i++;

    while (i < decompressedData.size()) {

        // Mode
        std::string mode;
        while (i < decompressedData.size() && decompressedData[i] != ' ')
            mode += decompressedData[i++];
        i++;

        // Name
        std::string filename;
        while (i < decompressedData.size() && decompressedData[i] != '\0')
            filename += decompressedData[i++];
        i++;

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

bool readObject(const std::string& hash, std::vector<byte>& content, bool includeHeader)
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
    if(!includeHeader)
    {
        while (i < decompressedData.size() && decompressedData[i] != '\0') {
            i++;
        }
        i++;
    }

    content = std::move(std::vector<byte>(decompressedData.begin() + i, decompressedData.end()));

    return true;
}
