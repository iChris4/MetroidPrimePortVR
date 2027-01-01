// PortCharacterTextures: the hash and names texture packs find a texture by.
#include "port_character_textures.h"

#include <cstdio>
#include <cstring>

static int failures = 0;
#define CHECK(x)                                                                                                       \
  do {                                                                                                                 \
    if (!(x)) {                                                                                                        \
      std::printf("port_character_textures.cpp:%d: FAIL: %s\n", __LINE__, #x);                                         \
      ++failures;                                                                                                      \
    }                                                                                                                  \
  } while (0)

int main() {
  using namespace PortCharacterTextures;
  const auto hash = [](const char* text) { return Hash(reinterpret_cast<const uint8_t*>(text), std::strlen(text)); };
  // xxHash's own results.
  CHECK(hash("") == 0xEF46DB3751D8E999ull);
  CHECK(hash("a") == 0xD24EC4F1A98C6E5Bull);
  CHECK(hash("abc") == 0x44BC2CF5AD770999ull);
  CHECK(hash("Nobody inspects the spammish repetition") == 0xFBCEA83C8A378BF1ull);

  uint32_t width = 0, height = 0;
  uint64_t found = 0;
  CHECK(ParseName("tex1_128x64_m_01f65d447deac776_14.dds", width, height, found) && width == 128 && height == 64 &&
        found == 0x01F65D447DEAC776ull);
  CHECK(ParseName("tex1_64x64_5a33c3c4b4912913_14.PNG", width, height, found) && found == 0x5A33C3C4B4912913ull);
  CHECK(!ParseName("tex1_64x64_5a33c3c4b4912913_5a33c3c4b4912913_9.png", width, height, found));
  CHECK(!ParseName("tex1_64x64_5a33c3c4b4912913_14_mip1.dds", width, height, found));
  CHECK(!ParseName("tex1_64x64_$_14.dds", width, height, found));
  CHECK(!ParseName("readme.txt", width, height, found));

  // A CMPR of 8x8: a block of 32 bytes, whatever follows it.
  std::vector<uint8_t> txtr = {0, 0, 0, 10, 0, 8, 0, 8, 0, 0, 0, 1};
  CHECK(!HashTxtr(txtr, found, width, height));
  txtr.resize(12 + 40, 7);
  CHECK(HashTxtr(txtr, found, width, height) && width == 8 && height == 8 && found == Hash(txtr.data() + 12, 32));
  if (failures == 0) {
    std::puts("port_character_textures: ok");
  }
  return failures != 0;
}
