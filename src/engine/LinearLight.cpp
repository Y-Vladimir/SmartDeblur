#include "LinearLight.h"

#include <cmath>

// Formulas are from the sRGB standard, IEC 61966-2-1
LinearLight::LinearLight() : decodeTable(256), encodeTable(ENCODE_TABLE_SIZE) {
    for (int i = 0; i < 256; i++) {
        double value = i/255.0;
        decodeTable[i] = 255*(value <= 0.04045 ? value/12.92 : std::pow((value + 0.055)/1.055, 2.4));
    }
    for (int i = 0; i < ENCODE_TABLE_SIZE; i++) {
        double value = double(i)/(ENCODE_TABLE_SIZE - 1);
        double encoded = value <= 0.0031308 ? value*12.92 : 1.055*std::pow(value, 1/2.4) - 0.055;
        encodeTable[i] = (unsigned char) (255*encoded + 0.5);
    }
}
