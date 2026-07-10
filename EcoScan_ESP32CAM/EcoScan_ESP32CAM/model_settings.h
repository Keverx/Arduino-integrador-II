#ifndef MODEL_SETTINGS_H
#define MODEL_SETTINGS_H

// Dimensiones de entrada del modelo (96x96 escala de grises)
constexpr int kNumCols = 96;
constexpr int kNumRows = 96;
constexpr int kNumChannels = 1;
constexpr int kMaxImageSize = kNumCols * kNumRows * kNumChannels;

// Clases del modelo
constexpr int kCategoryCount = 3;
constexpr const char* kCategoryLabels[kCategoryCount] = {
  "plastico",
  "vidrio",
  "papel"
};

#endif // MODEL_SETTINGS_H
