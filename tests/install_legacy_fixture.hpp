#pragma once
#include "install_state.hpp"
#include "install_payload.hpp"
#include <stdexcept>

// Qualification-only authoring of the frozen 0.0.5.1 schema. This writer does
// not call encode_state and deliberately has no schema-2/component support.
inline std::vector<std::uint8_t> install_schema1_fixture(const cpv::install::State& state){
    using namespace cpv::install;
    if(state.components!=viewer_component||state.files.size()!=2||!state.thumbnail_extensions.empty())throw std::invalid_argument("not a legacy viewer-only fixture");
    std::vector<std::uint8_t> bytes;
    auto number=[&](std::uint32_t n){for(unsigned i=0;i<4;++i)bytes.push_back(static_cast<std::uint8_t>(n>>(8*i)));};
    auto ascii=[&](std::string_view value){number(static_cast<std::uint32_t>(value.size()));bytes.insert(bytes.end(),value.begin(),value.end());};
    auto wide=[&](std::wstring_view value){number(static_cast<std::uint32_t>(value.size()));for(auto c:value){bytes.push_back(static_cast<std::uint8_t>(c));bytes.push_back(static_cast<std::uint8_t>(static_cast<unsigned>(c)>>8));}};
    ascii("CPV-INSTALL");number(1);wide(state.directory);ascii(state.owner);for(auto v:state.version)number(v);number(1);number(state.associations?1u:0u);
    number(2);for(const auto& file:state.files){wide(file.name);number(static_cast<std::uint32_t>(file.bytes));number(static_cast<std::uint32_t>(file.bytes>>32));ascii(file.hash);}
    number(static_cast<std::uint32_t>(state.registry.size()));for(const auto& value:state.registry){wide(value.key);wide(value.name);number(value.data.type);number(static_cast<std::uint32_t>(value.data.bytes.size()));bytes.insert(bytes.end(),value.data.bytes.begin(),value.data.bytes.end());}
    number(static_cast<std::uint32_t>(state.created_keys.size()));for(const auto& key:state.created_keys)wide(key);
    const auto checksum=sha256(bytes);bytes.insert(bytes.end(),checksum.begin(),checksum.end());return bytes;
}
