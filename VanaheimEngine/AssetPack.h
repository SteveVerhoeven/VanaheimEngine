#pragma once
#include <cstdint>
#include <fstream>
#include <map>
#include <memory>
#include <stdexcept>
#include <string>
#include <utility>

// VANPAK01: 8-byte magic, count, then (key size, payload size, CRC32,
// ASCII key, payload) records. Integers are unsigned little-endian 32-bit.
// The checksum covers key + payload and detects accidental corruption.
namespace AssetPack {
class Archive {
    std::map<std::string,std::string> files;
    std::size_t bytes=0;
    static std::uint32_t Number(std::istream& in){
        unsigned char raw[4]{};
        if(!in.read(reinterpret_cast<char*>(raw),4))throw std::runtime_error("Truncated asset header");
        return raw[0] | (std::uint32_t(raw[1])<<8) | (std::uint32_t(raw[2])<<16) | (std::uint32_t(raw[3])<<24);
    }
    static std::uint32_t Update(std::uint32_t crc,const std::string& value){
        for(char byte:value){
            crc^=static_cast<unsigned char>(byte);
            for(unsigned bit=0;bit<8;++bit)crc=(crc>>1)^((crc&1u)?0xedb88320u:0u);
        }
        return crc;
    }
public:
    explicit Archive(std::istream& in){
        char magic[8]{};
        if(!in.read(magic,8) || std::string(magic,8)!="VANPAK01")
            throw std::runtime_error("Unknown asset pack format");
        const auto count=Number(in);
        if(!count || count>1024)throw std::runtime_error("Invalid asset count");
        bytes=12;
        for(std::uint32_t i=0;i<count;++i){
            const auto keySize=Number(in);
            const auto length=Number(in);
            const auto checksum=Number(in);
            if(!keySize || keySize>255 || !length || length>32u*1024*1024 ||
               bytes+12+keySize+length>64u*1024*1024)throw std::runtime_error("Invalid asset size");
            std::string key(keySize,'\0');
            if(!in.read(key.data(),keySize) || key.front()=='/' || key.back()=='/' ||
               key.find_first_not_of("abcdefghijklmnopqrstuvwxyzABCDEFGHIJKLMNOPQRSTUVWXYZ0123456789_-./")!=std::string::npos ||
               key.find("..")!=std::string::npos || key.find("//")!=std::string::npos ||
               key.front()=='.' || key.find("/.")!=std::string::npos || files.count(key))
                throw std::runtime_error("Invalid or duplicate asset name");
            std::string data(length,'\0');
            if(!in.read(data.data(),length) || ~Update(Update(0xffffffffu,key),data)!=checksum)
                throw std::runtime_error("Damaged packed asset: "+key);
            bytes+=12+keySize+length;
            files.emplace(std::move(key),std::move(data));
        }
        if(in.peek()!=std::char_traits<char>::eof() || in.bad())throw std::runtime_error("Unexpected asset pack data");
    }
    std::size_t Count() const { return files.size(); }
    std::size_t Bytes() const { return bytes; }
    const std::string& Require(const std::string& path) const {
        // Existing engine paths are relative to the executable's directory.
        const auto key=path.compare(0,3,"../")==0?path.substr(3):path;
        const auto entry=files.find(key);
        if(entry==files.end())throw std::runtime_error("Missing packed asset: "+key);
        return entry->second;
    }
};

// Mounted once by the runtime before any engine services or workers start.
// The editor keeps its existing loose-file and hot reload behaviour.
inline std::unique_ptr<const Archive> mounted;
inline void Mount(const char* path){
    if(mounted)throw std::logic_error("An asset pack is already mounted");
    std::ifstream input(path,std::ios::binary);
    if(!input)throw std::runtime_error(std::string("Cannot open ")+path);
    mounted=std::make_unique<Archive>(input);
}
}
