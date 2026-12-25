#pragma once
#include <array>
static constexpr int kNumBands = 16;

// Центральные частоты 16 логарифмических полос (от саб-низа до щелчка/презенса)
static constexpr std::array<float, kNumBands> kBandCentersHz = {45.0f,   63.0f,   90.0f,   125.0f,  180.0f,  250.0f,
                                                                350.0f,  500.0f,  700.0f,  1000.0f, 1400.0f, 2000.0f,
                                                                2800.0f, 4000.0f, 5600.0f, 8000.0f};
