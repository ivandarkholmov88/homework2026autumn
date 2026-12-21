// Демонстрация работы системы классов лабораторной работы I. Включает:
//  * оценку математических ожиданий (задание 1);
//  * гистограммы вероятностей обычного броска, броска со штрафом и броска
//    с преимуществом (задание 2);
//  * демонстрацию DoubleDice и его варианта без множественного наследования
//    (задание 3).
#include <algorithm>
#include <array>
#include <cmath>
#include <cstddef>
#include <iomanip>
#include <iostream>
#include <string>
#include <vector>

#include "probability.hpp"

namespace {

constexpr std::size_t kBarWidth = 30;
constexpr unsigned kMaxHistogramRows = 100;
constexpr unsigned kRollsPerValue = 100000;

struct HistogramSeries {
  std::string title;
  std::vector<double> probabilities;  // индекс = значение - lo
};

// Распределение вероятностей значений [lo; hi] функцией value_probability.
std::vector<double> BuildDistribution(IRandomVariable& d, unsigned lo, unsigned hi, unsigned rolls) {
  std::vector<double> probabilities;
  probabilities.reserve(hi - lo + 1);
  for (unsigned value = lo; value <= hi; ++value) {
    probabilities.push_back(value_probability(value, d, rolls));
  }
  return probabilities;
}

// Горизонтальная гистограмма: одна строка - значение (или группа значений),
// для каждого ряда - столбец с процентом и масштабированной барной диаграммой.
void PrintHistogram(const std::string& source, unsigned lo, unsigned hi, const std::vector<HistogramSeries>& series,
                    unsigned rolls) {
  const unsigned count = hi - lo + 1;
  const unsigned bin_width = (count + kMaxHistogramRows - 1) / kMaxHistogramRows;
  const unsigned bins = (count + bin_width - 1) / bin_width;

  std::vector<std::vector<double>> binned(series.size());
  double max_probability = 0.0;
  for (std::size_t s = 0; s < series.size(); ++s) {
    binned[s].reserve(bins);
    for (unsigned b = 0; b < bins; ++b) {
      double probability = 0.0;
      for (unsigned i = 0; i < bin_width && b * bin_width + i < count; ++i) {
        probability += series[s].probabilities[b * bin_width + i];
      }
      binned[s].push_back(probability);
      max_probability = std::max(max_probability, probability);
    }
  }

  const auto old_precision = std::cout.precision();
  std::cout << "\nГистограмма вероятностей. Источник: " << source << ", " << rolls << " бросков на значение\n";
  std::cout << std::left << std::setw(10) << (bin_width == 1 ? "значение" : "значения") << " |";
  for (const auto& s : series) {
    std::cout << std::left << std::setw(static_cast<int>(kBarWidth + 9)) << (" " + s.title) << " |";
  }
  std::cout << '\n';

  for (unsigned b = 0; b < bins; ++b) {
    const unsigned bin_lo = lo + b * bin_width;
    const unsigned bin_hi = std::min(hi, bin_lo + bin_width - 1);
    std::string label = std::to_string(bin_lo);
    if (bin_width > 1) {
      label += ".." + std::to_string(bin_hi);
    }
    std::cout << std::right << std::setw(10) << label << " |";
    for (std::size_t s = 0; s < series.size(); ++s) {
      const double probability = binned[s][b];
      std::cout << ' ' << std::right << std::setw(6) << std::fixed << std::setprecision(2) << probability * 100.0
                << "% ";
      std::size_t bars = 0;
      if (probability > 0.0) {
        bars = static_cast<std::size_t>(std::lround(probability / max_probability * static_cast<double>(kBarWidth)));
        bars = std::max<std::size_t>(1, bars);
      }
      std::cout << std::string(bars, '#') << std::string(kBarWidth - bars, ' ') << " |";
    }
    std::cout << '\n';
  }
  std::cout << std::setprecision(static_cast<int>(old_precision));
}

void PrintExpectation(const std::string& title, IRandomVariable& d, unsigned rolls, double theory) {
  std::cout << "  " << std::left << std::setw(38) << title << std::right << " E = " << std::setw(9)
            << expected_value(d, rolls) << "  теория = " << theory << '\n';
}

// Теоретические математические ожидания для равновероятных исходов [1; n].
double TheoreticalPlain(unsigned n) {
  return (n + 1) / 2.0;
}

double TheoreticalPenalty(unsigned n) {
  return static_cast<double>(n + 1) * (2 * n + 1) / (6.0 * n);
}

double TheoreticalBonus(unsigned n) {
  return static_cast<double>(n + 1) - TheoreticalPenalty(n);
}

struct ThreeSixesTheory {
  double plain;
  double penalty;
  double bonus;
};

// Точные значения перебором всех 6^3 исходов суммы трёх кубиков:
//   E[min] = 2 + sum_k P(X >= k)^2,  E[max] = 2 + sum_k (1 - (1 - P(X >= k))^2).
ThreeSixesTheory ComputeThreeSixesTheory() {
  std::array<unsigned, 19> counts{};
  for (unsigned a = 1; a <= 6; ++a) {
    for (unsigned b = 1; b <= 6; ++b) {
      for (unsigned c = 1; c <= 6; ++c) {
        ++counts[a + b + c];
      }
    }
  }
  double expected_min = 2.0;
  double expected_max = 2.0;
  unsigned at_least = 216;
  for (unsigned k = 3; k <= 18; ++k) {
    if (k > 3) {
      at_least -= counts[k - 1];
    }
    const double survival = static_cast<double>(at_least) / 216.0;
    expected_min += survival * survival;
    const double below = 1.0 - survival;
    expected_max += 1.0 - below * below;
  }
  return ThreeSixesTheory{10.5, expected_min, expected_max};
}

void PrintFirstRolls(const std::string& title, IRandomVariable& d) {
  std::cout << "  " << title << ":";
  for (unsigned i = 0; i < 10; ++i) {
    std::cout << ' ' << d.roll();
  }
  std::cout << '\n';
}

}  // namespace

int main() {
  std::cout << std::fixed << std::setprecision(4);
  std::cout << "==================================================================\n"
            << "Лабораторная работа I. Вероятности - демонстрация системы классов\n"
            << "==================================================================\n";

  std::cout << "\n--- Задача 1. Рефакторинг ---\n";
  {
    Dice six_sided(6, 42);
    std::cout << "Dice[1;6]      (10^6 бросков): E = " << expected_value(six_sided, 1000000)
              << ", теория = " << TheoreticalPlain(6) << '\n';

    Dice first(6, 101);
    Dice second(6, 211);
    Dice third(6, 307);
    ThreeDicePool pool(first, second, third);
    std::cout << "ThreeDicePool  (10^6 бросков): E = " << expected_value(pool, 1000000)
              << ", теория = " << 3 * TheoreticalPlain(6) << '\n';

    // Пул принимает любые компоненты с методом roll(), а не только Dice:
    Dice p1(6, 42);
    Dice p2(6, 1337);
    Dice p3(6, 90210);
    PenaltyDice pen1(p1);
    PenaltyDice pen2(p2);
    PenaltyDice pen3(p3);
    ThreeDicePool penalty_pool(pen1, pen2, pen3);
    std::cout << "Пул из трёх PenaltyDice[1;6] (10^6 бросков): E = " << expected_value(penalty_pool, 1000000)
              << ", теория = " << 3 * ((6 + 1) * (2 * 6 + 1) / 36.0) << '\n';

    // Одна реализация expected_value обслуживает всю иерархию:
    Dice hundred(100, 2026);
    PenaltyDice penalty(hundred);
    BonusDice bonus(hundred);
    DoubleDice double_dice(hundred);
    DoubleDiceByComposition composed(hundred);
    std::cout << "\nПолиморфизм: одна функция expected_value работает со всеми классами:\n";
    PrintExpectation("Dice[1;100]", hundred, 1000000, TheoreticalPlain(100));
    PrintExpectation("ThreeDicePool = 3 x Dice[1;6]", pool, 1000000, 3 * TheoreticalPlain(6));
    PrintExpectation("PenaltyDice(Dice[1;100])", penalty, 1000000, TheoreticalPenalty(100));
    PrintExpectation("BonusDice(Dice[1;100])", bonus, 1000000, TheoreticalBonus(100));
    PrintExpectation("DoubleDice(Dice[1;100])", double_dice, 1000000, TheoreticalPenalty(100) + TheoreticalBonus(100));
    PrintExpectation("DoubleDiceByComposition", composed, 1000000, TheoreticalPenalty(100) + TheoreticalBonus(100));
  }

  std::cout << "\n--- Задача 2. Штрафы и преимущества ---\n";
  {
    Dice dice100(100, 555);
    std::cout << "value_probability для Dice[1;100] (10^6 бросков): P(1) = " << value_probability(1, dice100, 1000000)
              << ", P(50) = " << value_probability(50, dice100, 1000000)
              << ", P(100) = " << value_probability(100, dice100, 1000000) << " (теория 0.0100)\n";

    Dice plain_source(100, 54321);
    PenaltyDice penalty(plain_source);
    BonusDice bonus(plain_source);
    std::cout << "\nМатематические ожидания для Dice[1;100] (10^6 бросков):\n";
    PrintExpectation("обычный бросок", plain_source, 1000000, TheoreticalPlain(100));
    PrintExpectation("штраф: min двух бросков", penalty, 1000000, TheoreticalPenalty(100));
    PrintExpectation("бонус: max двух бросков", bonus, 1000000, TheoreticalBonus(100));

    auto plain100 = BuildDistribution(plain_source, 1, 100, kRollsPerValue);
    auto penalty100 = BuildDistribution(penalty, 1, 100, kRollsPerValue);
    auto bonus100 = BuildDistribution(bonus, 1, 100, kRollsPerValue);
    PrintHistogram("Dice[1;100]", 1, 100, {{"обычный", plain100}, {"штраф", penalty100}, {"бонус", bonus100}},
                   kRollsPerValue);

    Dice d1(6, 123457);
    Dice d2(6, 234569);
    Dice d3(6, 345679);
    ThreeDicePool pool(d1, d2, d3);
    PenaltyDice penalty_pool(pool);
    BonusDice bonus_pool(pool);
    const auto theory = ComputeThreeSixesTheory();
    std::cout << "\nМатематические ожидания для ThreeDicePool = 3 x Dice[1;6] (10^6 бросков):\n";
    PrintExpectation("обычный бросок", pool, 1000000, theory.plain);
    PrintExpectation("штраф: min двух бросков", penalty_pool, 1000000, theory.penalty);
    PrintExpectation("бонус: max двух бросков", bonus_pool, 1000000, theory.bonus);

    auto plain_pool = BuildDistribution(pool, 3, 18, kRollsPerValue);
    auto penalty_pool_dist = BuildDistribution(penalty_pool, 3, 18, kRollsPerValue);
    auto bonus_pool_dist = BuildDistribution(bonus_pool, 3, 18, kRollsPerValue);
    PrintHistogram("ThreeDicePool = 3 x Dice[1;6]", 3, 18,
                   {{"обычный", plain_pool}, {"штраф", penalty_pool_dist}, {"бонус", bonus_pool_dist}}, kRollsPerValue);
  }

  std::cout << "\n--- Задача 3. Множественное наследование ---\n";
  {
    Dice source(100, 777);
    DoubleDice double_dice(source);
    std::cout << "Математическое ожидание DoubleDice от Dice[1;100] (10^6 бросков):\n";
    PrintExpectation("DoubleDice = PenaltyDice + BonusDice", double_dice, 1000000,
                     TheoreticalPenalty(100) + TheoreticalBonus(100));
    std::cout << "  (E[DoubleDice] = E[PenaltyDice] + E[BonusDice] = 33.8350 + 67.1650)\n";

    auto double_dist = BuildDistribution(double_dice, 2, 200, kRollsPerValue);
    PrintHistogram("DoubleDice = PenaltyDice + BonusDice", 2, 200, {{"DoubleDice", double_dist}}, kRollsPerValue);

    // Вариант без множественного наследования даёт ту же последовательность бросков:
    Dice source_a(100, 999);
    Dice source_b(100, 999);
    DoubleDice by_mi(source_a);
    DoubleDiceByComposition by_composition(source_b);
    std::cout << "\nОдинаковые семена - одинаковые последовательности:\n";
    PrintFirstRolls("DoubleDice              ", by_mi);
    PrintFirstRolls("DoubleDiceByComposition ", by_composition);
    std::cout << "\nТот же результат достигается композицией вместо множественного наследования.\n";
  }

  return 0;
}
