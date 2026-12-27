// Syntaksfarger for NC-kode (samme regler som i nettversjonen)
#pragma once
#include <string>
#include <vector>

enum Tok : unsigned char { T_NONE, T_CMT, T_ERR, T_NN, T_VAR, T_KW, T_PROG, T_G, T_M, T_T, T_FS, T_IJK, T_AX, T_N };
struct Span { int s, e; Tok t; };
void tokenize(const std::string& line, std::vector<Span>& out);
