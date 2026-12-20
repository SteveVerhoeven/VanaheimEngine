#pragma once
#include "EditorLayout.h"
#include <cstdint>
#include <sstream>

// One bounded file per slot. Names are display text, never filesystem paths.
struct LayoutPreset {
    std::string name;
    EditorLayout panels;
    std::string docking;
    static constexpr size_t limit=1024*1024;
    static bool ValidName(const std::string& value){
        return !value.empty() && value.size()<=47 && value.find_first_not_of(' ')!=std::string::npos &&
            value.find_first_of("\r\n#") == std::string::npos && value.find('\0')==std::string::npos;
    }
    static std::uint32_t Checksum(const std::string& data){
        std::uint32_t sum=2166136261u;
        for(unsigned char c:data)sum=(sum^c)*16777619u;
        return sum;
    }
    std::string Encode() const {
        std::ostringstream values;
        values<<name<<'\n';
        panels.Write(values);
        values<<'\n'<<docking;
        const auto data=values.str();
        return "vanir-layout-1 "+std::to_string(Checksum(data))+"\n"+data;
    }
    bool Read(std::istream& stream){
        *this={};
        std::string text;
        stream.seekg(0,std::ios::end);
        const std::streamoff length=stream.tellg();
        if(length<=0 || length>static_cast<std::streamoff>(limit))return false;
        stream.seekg(0);
        text.resize(static_cast<size_t>(length));
        stream.read(text.data(),static_cast<std::streamsize>(text.size()));
        if(!stream || stream.gcount()!=static_cast<std::streamsize>(text.size()))return false;
        const auto line=text.find('\n');
        if(line==std::string::npos || text.find('\0')!=std::string::npos)return false;
        const auto data=text.substr(line+1);
        if(text.substr(0,line)!="vanir-layout-1 "+std::to_string(Checksum(data)))return false;
        LayoutPreset parsed;
        std::istringstream input(data);
        std::string settings;
        if(!std::getline(input,parsed.name) || !ValidName(parsed.name) || !std::getline(input,settings))return false;
        std::istringstream values(settings);
        if(!parsed.panels.Read(values) || values.peek()!=std::char_traits<char>::eof())return false;
        parsed.docking.assign(std::istreambuf_iterator<char>(input),std::istreambuf_iterator<char>());
        if(parsed.docking.find("[Docking][Data]\n")==std::string::npos ||
           parsed.docking.find("[Window][DockSpace]")==std::string::npos)return false;
        *this=std::move(parsed);
        return true;
    }
};
