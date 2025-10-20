#include "helper.hxx"

int compressZlib(std::vector<unsigned char>& source, std::vector<unsigned char> &destination) {
    unsigned long source_length = source.size();
    uLongf destination_length = compressBound(source_length);

    destination.resize(destination_length);

    Bytef *source_data = source.data();
    int return_value = compress(destination.data(), &destination_length, source_data, source_length);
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
            outBuf.data(),
            outBuf.data() + produced
            );
    } while (ret != Z_STREAM_END);

    inflateEnd(&strm);
}

void decompressObject(std::string& path, std::vector<unsigned char>& decompressedData)
{
    std::ifstream objectFile(path, std::ios::binary | std::ios::ate);

    if(objectFile.is_open()){

        size_t fileSize = objectFile.tellg();
        objectFile.seekg(0, std::ios::beg);
        std::vector<unsigned char> compressedData;
        compressedData.resize(fileSize);
        objectFile.read(reinterpret_cast<char*>(compressedData.data()), fileSize);
        decodeZlib(compressedData, decompressedData);
    }
}

void computeSha1Digest(std::vector<unsigned char>& rdata, std::vector<unsigned char>& digest)
{
    digest.resize(SHA_DIGEST_LENGTH);
    SHA1(rdata.data(), rdata.size(), digest.data());
}