#include "probability.hpp"

double expected_value(IRandomVariable& d, unsigned number_of_rolls) {  // NOLINT(readability-identifier-naming)
  if (number_of_rolls == 0) {
    return 0.0;
  }
  auto accum = 0llu;
  for (unsigned cnt = 0; cnt != number_of_rolls; ++cnt) {
    accum += d.roll();
  }
  return static_cast<double>(accum) / static_cast<double>(number_of_rolls);
}

double value_probability(unsigned value, IRandomVariable& d,  // NOLINT(readability-identifier-naming)
                         unsigned number_of_rolls) {
  if (number_of_rolls == 0) {
    return 0.0;
  }
  unsigned hits = 0;
  for (unsigned cnt = 0; cnt != number_of_rolls; ++cnt) {
    if (d.roll() == value) {
      ++hits;
    }
  }
  return static_cast<double>(hits) / static_cast<double>(number_of_rolls);
}
