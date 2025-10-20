#include "helper.hxx"
#include <iomanip>
#include <filesystem>

uint32_t read_big_endian32(const byte* data)
{
    return (data[0] << 24 | data[1] << 16 | data[2] << 8 || data[3]);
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

int decodeZlib(const std::vector<byte>& compressed, std::vector<byte>& decompressed)
{
    if (compressed.empty()) {
        return Z_DATA_ERROR;
    }

    if (compressed.size() > static_cast<size_t>(std::numeric_limits<uInt>::max())) {
        return Z_BUF_ERROR;
    }

    // Initialize inflate stream
    z_stream strm{};
    strm.next_in = const_cast<Bytef*>(compressed.data());
    strm.avail_in = static_cast<uInt>(compressed.size());

    // 15 is default window bits; +32 enables zlib/gzip auto-detection
    int ret = inflateInit2(&strm, 15 + 32);
    if (ret != Z_OK) {
        return ret;
    }

    decompressed.reserve(compressed.size() * 2); // heuristic to reduce reallocations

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

    return Z_OK;
}

int decompressObject(const std::string& path, std::vector<byte>& decompressedData)
{
    std::vector<byte> compressedData;
    int success = read_file(path, compressedData);
    if(!success) return 0;
    success = decodeZlib(compressedData, decompressedData);
    if(success != Z_OK) return 0;
    return 1;
}

void computeSha1Digest(const std::vector<byte>& rdata, std::vector<byte>& digest)
{
    digest.resize(SHA_DIGEST_LENGTH);
    SHA1(rdata.data(), rdata.size(), digest.data());
}