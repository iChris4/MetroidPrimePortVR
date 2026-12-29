#include "port_pal_languages.h"
#include "port_bytes.h"

#include "port_mods.h"

#include <algorithm>
#include <zlib.h>

namespace PortPalLanguages {
namespace {

constexpr uint32_t kSTRG = 0x53545247;  // 'STRG'

bool IsTokenCharacter(wchar_t c) {
  return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'Z') || (c >= L'a' && c <= L'z') || c == L'_';
}

bool IsHexDigit(wchar_t c) { return (c >= L'0' && c <= L'9') || (c >= L'A' && c <= L'F') || (c >= L'a' && c <= L'f'); }

wchar_t UpperAscii(wchar_t c) { return c >= L'a' && c <= L'z' ? c - (L'a' - L'A') : c; }

bool MatchesId(const std::wstring& text, size_t at, const wchar_t* id) {
  for (size_t i = 0; i < 8; ++i) {
    if (UpperAscii(text[at + i]) != id[i]) {
      return false;
    }
  }
  return true;
}

using port::ReadBE32;

std::string TypeName(uint32_t type) {
  const char name[4] = {char(type >> 24), char(type >> 16), char(type >> 8), char(type)};
  return std::string(name, 4);
}

}  // namespace

bool AdaptImportedImages(std::wstring& text, const std::function<bool(uint32_t id)>& has) {
  // Wii art, and the GameCube button CTextParser.cpp's kPortWiiPrompts draws in its place, with the
  // size Trilogy's own text gives that one.
  static const struct {
    const wchar_t* wii;
    const wchar_t* gc;
  } kPrompts[] = {
      {L"FD49A515", L"SI,0.70,0.68,05AF9CAA"}, {L"DBAF2EC1", L"SI,0.70,0.68,833BEE04"},
      {L"CAA9C2A7", L"SI,1.0,1.0,46434ED3"},   {L"EE7091F4", L"SI,0.70,1.0,2176CFF9"},
      {L"660279AF", L"SI,0.6,0.85,2A13C23E"},  {L"DD924E6B", L"SI,0.6,0.85,F13452F8"},
  };
  bool changed = false;
  for (size_t tag = text.find(L"&image="); tag != std::wstring::npos; tag = text.find(L"&image=", tag)) {
    const size_t value = tag + 7;
    const size_t end = text.find(L';', value);
    if (end == std::wstring::npos) {
      break;
    }
    std::wstring inside = text.substr(value, end - value);
    if (inside.find(L'&') != std::wstring::npos) {
      tag = value;
      continue;
    }
    bool found = true;
    for (const auto& prompt : kPrompts) {
      if (inside.size() >= 8 && inside.compare(inside.size() - 8, 8, prompt.wii) == 0) {
        text.replace(value, inside.size(), prompt.gc);
        inside = prompt.gc;
        changed = true;
        break;
      }
    }
    for (size_t at = 0; at < inside.size();) {
      const size_t comma = std::min(inside.find(L',', at), inside.size());
      const std::wstring part = inside.substr(at, comma - at);
      if (part.size() == 8 && part.find_first_not_of(L"0123456789ABCDEFabcdef") == std::wstring::npos) {
        found = found && has(uint32_t(std::stoul(part, nullptr, 16)));
      }
      at = comma + 1;
    }
    if (found) {
      tag = value;
    } else {
      text.erase(tag, text.find(L';', tag) + 1 - tag);
      changed = true;
    }
  }
  return changed;
}

bool RemapImportedImageTextureIds(std::wstring& text) {
  // PAL STRG_Main source string 50 follows USA string 49 by icon order. The
  // localized PAL legends use several ids for the same three USA-only icon
  // slots: 6 Elevator, 7 Missile Recharge, and 8 Save Station.
  static const wchar_t* const kPalIds[] = {
      L"323A83B3", L"A9ABC1A5", L"FAB0528D",  // Elevator
      L"2CE9B190", L"DE6901DE",                // Missile Recharge
      L"7FF222B8", L"E7B56235",                // Save Station
  };
  static const wchar_t* const kUsaIds[] = {
      L"8A78A5BF", L"8A78A5BF", L"8A78A5BF",  // USA legend entry 6
      L"39C0091E", L"39C0091E",                // USA legend entry 7
      L"C6FA23D1", L"C6FA23D1",                // USA legend entry 8
  };
  bool changed = false;
  for (size_t tag = text.find(L"&image="); tag != std::wstring::npos;) {
    const size_t value = tag + 7;
    const size_t end = text.find(L';', value);
    if (end == std::wstring::npos) {
      break;  // A partial tag is not a reference.
    }
    const size_t nestedTag = text.find(L'&', value);
    if (nestedTag != std::wstring::npos && nestedTag < end) {
      // Don't interpret an unterminated tag's contents as another image tag.
      tag = text.find(L"&image=", end + 1);
      continue;
    }

    for (size_t at = value; at + 8 <= end;) {
      bool isHex = true;
      for (size_t i = 0; i < 8; ++i) {
        isHex = isHex && IsHexDigit(text[at + i]);
      }
      const bool leftBoundary = at == value || !IsTokenCharacter(text[at - 1]);
      const bool rightBoundary = at + 8 == end || !IsTokenCharacter(text[at + 8]);
      if (isHex && leftBoundary && rightBoundary) {
        for (size_t i = 0; i < sizeof(kPalIds) / sizeof(kPalIds[0]); ++i) {
          if (MatchesId(text, at, kPalIds[i])) {
            text.replace(at, 8, kUsaIds[i]);
            changed = true;
            break;
          }
        }
        at += 8;
      } else {
        ++at;
      }
    }
    tag = text.find(L"&image=", end + 1);
  }
  return changed;
}

bool ReadPakStrgs(const ReadAt& read, std::map<uint32_t, std::vector<uint8_t>>& out, std::string& error) {
  std::map<ResourceKey, std::vector<uint8_t>> found;
  if (!ReadPakResources(read, [](uint32_t type, uint32_t) { return type == kSTRG; }, found, error)) {
    return false;
  }
  for (auto& [key, data] : found) {
    out.try_emplace(key.second, std::move(data));
  }
  return true;
}

bool FontTexture(const std::vector<uint8_t>& font, uint32_t& texture) {
  // FONT, version, mono width/height, baseline (v1+), line margin (v2+), two
  // bools, two ints, a NUL-ended name, then the TXTR id (CRasterFont).
  if (font.size() < 8 || ReadBE32(font.data()) != 0x464F4E54u) {
    return false;
  }
  const uint32_t version = ReadBE32(font.data() + 4);
  if (version > 4) {
    return false;
  }
  size_t at = 8 + 8 + (version >= 1 ? 4 : 0) + (version >= 2 ? 4 : 0) + 2 + 8;
  while (at < font.size() && font[at] != 0) {
    ++at;
  }
  if (at + 5 > font.size()) {
    return false;
  }
  texture = ReadBE32(font.data() + at + 1);
  return true;
}

bool ReadPakResources(const ReadAt& read, const std::function<bool(uint32_t type, uint32_t id)>& want,
                      std::map<ResourceKey, std::vector<uint8_t>>& out, std::string& error) {
  std::vector<uint8_t> header;
  PortMods::PakTable table;
  size_t needed = 0x10000;
  bool parsed = false;
  while (needed <= (64u << 20)) {
    header.resize(needed);
    const size_t got = read(0, header.data(), header.size());
    if (PortMods::ParsePakTable(header.data(), got, table, needed)) {
      parsed = true;
      break;
    }
    if (got < header.size() || needed <= header.size()) {
      break;
    }
  }
  if (!parsed) {
    error = "not a Metroid Prime PAK";
    return false;
  }
  for (const PortMods::PakResource& res : table.resources) {
    const ResourceKey key(res.type, res.id);
    if (out.count(key) != 0 || !want(res.type, res.id)) {
      continue;
    }
    const std::string what = TypeName(res.type) + " " + std::to_string(res.id);
    std::vector<uint8_t> raw(res.size);
    if (read(res.offset, raw.data(), raw.size()) != raw.size()) {
      error = "could not read " + what;
      return false;
    }
    if (res.compressed != 0) {
      // A big-endian length, then a zlib stream.
      if (raw.size() < 6) {
        error = what + " is cut short";
        return false;
      }
      std::vector<uint8_t> data(ReadBE32(raw.data()));
      uLongf length = uLongf(data.size());
      if (uncompress(data.data(), &length, raw.data() + 4, uLong(raw.size() - 4)) != Z_OK || length != data.size()) {
        error = "could not decompress " + what;
        return false;
      }
      raw = std::move(data);
    }
    out[key] = std::move(raw);
  }
  return true;
}

bool IsStringTable(const std::vector<uint8_t>& data) {
  if (data.size() < 16 || ReadBE32(data.data()) != 0x87654321u || ReadBE32(data.data() + 4) != 0) {
    return false;
  }
  const uint64_t languages = ReadBE32(data.data() + 8);
  const uint64_t tableEnd = 16 + languages * 8;
  if (languages == 0 || tableEnd > data.size()) {
    return false;
  }
  for (uint64_t i = 0; i < languages; ++i) {
    const uint64_t at = tableEnd + ReadBE32(data.data() + 16 + i * 8 + 4);
    if (at + 4 > data.size() || at + 4 + ReadBE32(data.data() + at) > data.size()) {
      return false;
    }
  }
  return true;
}

}  // namespace PortPalLanguages
