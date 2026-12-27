#include "png.h"

#include <cstdint>
#include <vector>

#include "files.h"

static uint32_t crcT[256];
static void crcInit() { for (uint32_t n = 0; n < 256; n++) { uint32_t c = n; for (int k = 0; k < 8; k++) c = c & 1 ? 0xedb88320u ^ (c >> 1) : c >> 1; crcT[n] = c; } }
static uint32_t crc(const unsigned char* b, size_t n, uint32_t c = 0xffffffffu) { for (size_t i = 0; i < n; i++) c = crcT[(c ^ b[i]) & 255] ^ (c >> 8); return c; }
static void be32(std::string& o, uint32_t v) { o += char(v >> 24); o += char(v >> 16); o += char(v >> 8); o += char(v); }
static void chunk(std::string& o, const char* t, const std::string& d) {
  be32(o, (uint32_t)d.size());
  std::string x = std::string(t, 4) + d;
  o += x;
  be32(o, crc((const unsigned char*)x.data(), x.size()) ^ 0xffffffffu);
}
bool writePng(const std::string& path, int w, int h, const unsigned char* rgba) {
  crcInit();
  std::string raw;
  raw.reserve((size_t)(w * 4 + 1) * h);
  for (int y = 0; y < h; y++) { raw += char(0); raw.append((const char*)rgba + (size_t)y * w * 4, (size_t)w * 4); }
  // zlib med lagrede (ukomprimerte) blokker
  std::string z;
  z += char(0x78); z += char(0x01);
  size_t pos = 0;
  uint32_t a = 1, b = 0;
  for (unsigned char c : raw) { a = (a + c) % 65521; b = (b + a) % 65521; }
  do {
    size_t n = std::min<size_t>(65535, raw.size() - pos);
    bool last = pos + n >= raw.size();
    z += char(last ? 1 : 0);
    z += char(n & 255); z += char(n >> 8); z += char(~n & 255); z += char((~n >> 8) & 255);
    z.append(raw, pos, n);
    pos += n;
  } while (pos < raw.size());
  be32(z, (b << 16) | a);
  std::string o = "\x89PNG\r\n\x1a\n";
  std::string hd;
  be32(hd, w); be32(hd, h);
  hd += char(8); hd += char(6); hd += char(0); hd += char(0); hd += char(0);
  chunk(o, "IHDR", hd);
  chunk(o, "IDAT", z);
  chunk(o, "IEND", "");
  return files::writeAtomic(path, o);
}
