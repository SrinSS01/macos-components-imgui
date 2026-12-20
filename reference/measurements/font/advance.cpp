#include <ft2build.h>
#include FT_FREETYPE_H
#include FT_MULTIPLE_MASTERS_H
#include <vector>
#include <string>
#include <cstdio>
int main(){
 FT_Library ft;FT_Init_FreeType(&ft);
 FT_Face f;FT_New_Face(ft,"/System/Library/Fonts/SFNS.ttf",0,&f);
 FT_MM_Var* a; FT_Get_MM_Var(f,&a);
 std::vector<FT_Fixed> coords;for(int j=0;j<a->num_axis;j++){
 auto ax=a->axis[j];printf("%s min=%g def=%g max=%g\n",ax.name,ax.minimum/65536.,ax.def/65536.,ax.maximum/65536.);
 coords.push_back(ax.def);}
 for(int sz:{9,10,11,12,13,14,15,16,17}){
 for(int op:{0,1}){
 for(int j=0;j<a->num_axis;j++)if(std::string(a->axis[j].name)=="OpticalSize")coords[j]=op?sz*65536:a->axis[j].def;
 FT_Set_Var_Design_Coordinates(f,coords.size(),coords.data());
 FT_Set_Pixel_Sizes(f,0,sz);
 float x=0;for(char c:std::string("Continue")){FT_Load_Char(f,c,FT_LOAD_NO_HINTING);printf("%c %g ",c,x);x+=f->glyph->advance.x/64.f;}
 printf("total=%g\n",x);}
 }
}
