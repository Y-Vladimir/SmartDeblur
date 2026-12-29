#ifndef LINEARLIGHT_H
#define LINEARLIGHT_H

#include <vector>

// Image files keep brightness in the non-linear sRGB scale, but lens and motion blur mix the real (linear) light.
// So the image must be converted to linear light before deconvolution and back after it. Both scales are 0..255
class LinearLight {

public:
    LinearLight();

    double decode(int value) const {
        return decodeTable[value];
    }

    // Value out of the range is clipped
    int encode(double value) const {
        if (!(value > 0)) {
            return 0;
        }
        if (value >= 255) {
            return 255;
        }
        return encodeTable[int(value*(ENCODE_TABLE_SIZE - 1)/255 + 0.5)];
    }

private:
    // Dark tones need about 12 steps per one linear level, this size has a margin
    static const int ENCODE_TABLE_SIZE = 1 << 15;

    std::vector<double> decodeTable;
    std::vector<unsigned char> encodeTable;
};

#endif // LINEARLIGHT_H
