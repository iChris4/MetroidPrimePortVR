// The Trilogy HUD import: which resources are taken, and their ids.
#include "port_test.h"
#include "port_trilogy_hud.h"

#include <map>

using namespace PortTrilogyHud;

namespace {
using Bytes = std::vector<uint8_t>;
constexpr uint32_t kTexture = FourCC("TXTR");
constexpr uint32_t kModel = FourCC("CMDL");
constexpr uint32_t kFrame = FourCC("FRME");

void Put(Bytes& out, uint32_t value) {
  for (int i = 3; i >= 0; --i) {
    out.push_back(uint8_t(value >> (8 * i)));
  }
}
uint32_t Get(const Bytes& data, size_t at) {
  return uint32_t(data[at]) << 24 | uint32_t(data[at + 1]) << 16 | uint32_t(data[at + 2]) << 8 | data[at + 3];
}
Bytes With(std::initializer_list<uint32_t> values, int offset = 0) {
  Bytes out(size_t(offset), 9);
  for (const uint32_t value : values) {
    Put(out, value);
  }
  return out;
}
} // namespace

int main() {
  // A PAK's names.
  Bytes pak = With({0x00030005, 0, 2, kFrame, 0x11111111, 3});
  pak.insert(pak.end(), {'a', 'b', 'c'});
  for (const uint8_t byte : With({kFrame, 0x22222222, 1})) {
    pak.push_back(byte);
  }
  pak.push_back('d');
  std::map<std::string, Named> names;
  REQUIRE(ParsePakNames(pak.data(), pak.size(), names));
  REQUIRE(names.size() == 2 && names["abc"].id == 0x11111111 && names["d"].id == 0x22222222);
  names.clear();
  REQUIRE(!ParsePakNames(pak.data(), pak.size() - 1, names) && !ParsePakNames(pak.data(), 11, names));

  // The visor's frame has a model, off any alignment, and a texture; the beam's the same model. The
  // model has three textures: one the disc has alike, one it has otherwise, one it lacks. The first
  // word of a texture is another's id, and is left alone.
  constexpr uint32_t kVisor = 0xaaaa0001, kBeam = 0xaaaa0002, kMesh = 0xbbbb0001;
  constexpr uint32_t kSame = 0xcccc0001, kOther = 0xcccc0002, kNew = 0xcccc0003;
  std::map<uint32_t, std::pair<uint32_t, Bytes>> wii = {
      {kVisor, {kFrame, With({kMesh, 7, kNew}, 3)}},
      {kBeam, {kFrame, With({1, kMesh})}},
      {kMesh, {kModel, With({kSame, kOther, kNew})}},
      {kSame, {kTexture, With({5})}},
      {kOther, {kTexture, With({6})}},
      {kNew, {kTexture, With({kOther})}},
  };
  std::map<uint32_t, std::pair<uint32_t, Bytes>> disc = {
      {kSame, {kTexture, With({5})}},
      {kOther, {kTexture, With({60})}},
  };
  std::map<std::string, Bytes> written;
  Io io;
  io.wiiType = [&wii](uint32_t id) {
    const auto found = wii.find(id);
    return found != wii.end() && found->second.first != kFrame ? found->second.first : 0;
  };
  io.wii = [&wii](uint32_t type, uint32_t id, Bytes& out) {
    const auto found = wii.find(id);
    if (found == wii.end() || found->second.first != type) {
      return false;
    }
    out = found->second.second;
    return true;
  };
  io.discHas = [&disc](uint32_t id) { return disc.count(id) != 0; };
  io.disc = [&disc](uint32_t, uint32_t id, Bytes& out) {
    out = disc[id].second;
    return true;
  };
  io.write = [&written](const std::string& name, const Bytes& data) {
    written[name] = data;
    return true;
  };
  const std::vector<Wanted> wanted = {{kFrame, kVisor, FourCC("PRV1")}, {kFrame, kBeam, FourCC("PRB1")}};
  REQUIRE(FindRoot("FRME_VisorSelect")->id == FourCC("PRV1") && FindRoot("FRME_Other") == nullptr);
  int files = 0;
  std::string error;
  REQUIRE(Convert(io, wanted, files, error));
  REQUIRE(files == 5 && written.size() == 5);
  REQUIRE(written.count("50525631.FRME") == 1 && written.count("50524231.FRME") == 1);
  REQUIRE(written.count("CCCC0001.TXTR") == 0 && written.count("CCCC0002.TXTR") == 0); // the disc's stay
  const Bytes& visor = written["50525631.FRME"];
  REQUIRE(visor.size() == 15 && visor[0] == 9 && Get(visor, 3) == kMesh && Get(visor, 11) == kNew);
  const Bytes& mesh = written["BBBB0001.CMDL"];
  const uint32_t moved = Get(mesh, 4);
  REQUIRE(Get(mesh, 0) == kSame && Get(mesh, 8) == kNew && moved != kOther && disc.count(moved) == 0);
  char name[16];
  std::snprintf(name, sizeof(name), "%08X.TXTR", moved);
  REQUIRE(written.count(name) == 1 && Get(written[name], 0) == 6);
  REQUIRE(Get(written["CCCC0003.TXTR"], 0) == kOther);

  // A button's picture stays the disc's, though the image has another.
  written.clear();
  io.prompt = [](uint32_t id) { return id == kOther; };
  REQUIRE(Convert(io, wanted, files, error));
  REQUIRE(files == 4 && Get(written["BBBB0001.CMDL"], 4) == kOther);

  // Something it uses is missing.
  wii.erase(kNew);
  io.wiiType = [](uint32_t id) { return id == kNew ? kTexture : 0; };
  REQUIRE(!Convert(io, wanted, files, error) && error.find("CCCC0003.TXTR") != std::string::npos);
  return 0;
}
