// Liten PNG-skriver (ukomprimert deflate) for skjermbilder og bilde av plottet
#pragma once
#include <string>
bool writePng(const std::string& path, int w, int h, const unsigned char* rgba);
