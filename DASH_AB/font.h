#ifndef FONT_H
#define FONT_H
// the 3x5 stroke font of the mockup, drawn once into bitmaps (DASH41: R with its right side cut at the top and middle, it read as an A)
static const char PROGMEM fontChars[] = " !-./0123456789:<>ABCDEFGHIJKLMNOPQRSTUVWXYZ";
// the same glyphs drawn once at scale 1 (the 2D text): 3 columns of 5 rows per glyph, in fontChars order
static const uint8_t PROGMEM fontBits[132] = {0,0,0,0,23,0,4,4,4,0,16,0,16,12,3,31,17,31,18,31,16,29,21,23,21,21,31,7,4,31,23,21,29,31,21,29,1,1,31,31,21,31,23,21,31,0,10,0,4,10,17,17,10,4,30,5,30,31,21,10,14,17,17,31,17,14,31,21,17,31,5,1,14,21,29,31,4,31,17,31,17,24,16,15,31,10,17,31,16,16,31,2,31,31,6,31,14,17,14,31,5,7,14,21,30,31,5,26,23,21,29,1,31,1,31,16,31,3,28,7,31,12,31,25,6,25,1,30,3,25,23,17};
#endif
