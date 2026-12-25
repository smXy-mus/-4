#pragma once
#include <SDL.h>
#include <cctype>
#include <string>
namespace hubui {
// Tiny built-in 5x7 uppercase font; no external font assets.
inline void text(SDL_Renderer* r, int x, int y, const std::string& s, int scale=3) {
    static const unsigned char glyphs[][7] = {
      {14,17,17,31,17,17,17},{30,17,17,30,17,17,30},{14,17,16,16,16,17,14},
      {30,17,17,17,17,17,30},{31,16,16,30,16,16,31},{31,16,16,30,16,16,16},
      {14,17,16,23,17,17,14},{17,17,17,31,17,17,17},{14,4,4,4,4,4,14},
      {7,2,2,2,18,18,12},{17,18,20,24,20,18,17},{16,16,16,16,16,16,31},
      {17,27,21,21,17,17,17},{17,25,21,19,17,17,17},{14,17,17,17,17,17,14},
      {30,17,17,30,16,16,16},{14,17,17,17,21,18,13},{30,17,17,30,20,18,17},
      {15,16,16,14,1,1,30},{31,4,4,4,4,4,4},{17,17,17,17,17,17,14},
      {17,17,17,17,17,10,4},{17,17,17,21,21,21,10},{17,17,10,4,10,17,17},
      {17,17,10,4,4,4,4},{31,1,2,4,8,16,31}
    };
    static const unsigned char digits[][7] = {
      {14,17,19,21,25,17,14},{4,12,4,4,4,4,14},{14,17,1,2,4,8,31},
      {30,1,1,14,1,1,30},{2,6,10,18,31,2,2},{31,16,16,30,1,1,30},
      {14,16,16,30,17,17,14},{31,1,2,4,8,8,8},{14,17,17,14,17,17,14},
      {14,17,17,15,1,1,14}
    };
    for (unsigned char ch : s) {
        if (x > 1250-5*scale) break;
        ch=static_cast<unsigned char>(std::toupper(ch));
        if (ch >= 'A' && ch <= 'Z') {
            for (int j=0;j<7;++j) for (int i=0;i<5;++i)
                if (glyphs[ch-'A'][j] & (1 << (4-i))) {
                    SDL_Rect p{x+i*scale,y+j*scale,scale,scale}; SDL_RenderFillRect(r,&p);
                }
        } else if (ch >= '0' && ch <= '9') {
            for (int j=0;j<7;++j) for (int i=0;i<5;++i)
                if (digits[ch-'0'][j] & (1 << (4-i))) {
                    SDL_Rect p{x+i*scale,y+j*scale,scale,scale}; SDL_RenderFillRect(r,&p);
                }
        } else if (ch == '.') {
            SDL_Rect p{x+2*scale,y+6*scale,scale,scale}; SDL_RenderFillRect(r,&p);
        }
        x+=6*scale;
    }
}
}
