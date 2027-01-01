// tilfeldige verktøykommentarer gjennom tolkeren (bygges med ASan/UBSan)
#include "ui/toolmesh.h"
#include <cstdio>
int main(){unsigned s=3;auto R=[&]{s=s*1103515245+12345;return (s>>16)&0x7fff;};const char*W[]={"462.1-0850-026","862.1-0001-999","FORSENKER","60 GRADER","0 GRADER","CNMG 120408","VBMT","FORM","7.283 DIA.","STEP","DRILL","SPOT","|","\xC3\x98","GROOVING","0.3 RAD.","999999999","-","46","ENDMILL","99 GR"};for(int i=0;i<60000;i++){std::string a,b;for(int k=R()%6;k>=0;k--)a+=std::string(W[R()%21])+" ";for(int k=R()%8;k>=0;k--)b+=std::string(W[R()%21])+(R()%2?" ":"");ToolDef d=toolDefFromText(a);refineTool(d,b);toolSummary(d);toolProfile(d);toolBody(d);if(i%60==0&&d.round())millMesh(d);}puts("ok");}
