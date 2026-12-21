// Лабораторная работа I. Вероятности. Весь проект в одном файле:
//   * система классов случайных величин (задание 1);
//   * PenaltyDice / BonusDice и value_probability (задание 2);
//   * DoubleDice с множественным наследованием и без него (задание 3).
// Программа вычисляет математические ожидания и распределения вероятностей
// и сохраняет данные для графиков в текстовые файлы каталога data/:
//   expectations.txt, dice100.txt, three_dice.txt, double_dice.txt
// Графики строятся скриптом plots.py (matplotlib).
#include <sys/stat.h>
#ifdef _WIN32
#include <direct.h>  // _mkdir в Windows
#endif

#include <array>
#include <cerrno>
#include <cmath>
#include <cstddef>
#include <cstdlib>
#include <fstream>
#include <functional>
#include <iomanip>
#include <iostream>
#include <random>
#include <string>
#include <vector>

// ============ Задание 1: система классов ============

// Абстрактная база иерархии: случайная величина с дискретным набором состояний.
// Имя начинается с "I" по конвенции репозитория для абстрактных классов.
class IRandomVariable {
 public:
  IRandomVariable() = default;
  virtual ~IRandomVariable() = default;

  // Очередной бросок. Имя метода задано условием лабораторной работы.
  virtual unsigned roll() = 0;  // NOLINT(readability-identifier-naming)
};

// Кубик: равновероятные исходы 1..max. Владеет RNG-кодом, который
// переиспользуется всей иерархии через ссылку на базовый класс.
class Dice : public IRandomVariable {
 public:
  Dice(unsigned max, unsigned seed) : dstr_(1, max), reng_(seed) {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    return dstr_(reng_);
  }

 private:
  std::uniform_int_distribution<unsigned> dstr_;
  std::default_random_engine reng_;
};

// Пул из трёх случайных величин: исход - сумма исходов компонент.
// Компоненты задаются через базу иерархии, поэтому пул работает с любым
// классом, реализующим roll(), а не только с Dice.
class ThreeDicePool : public IRandomVariable {
 public:
  ThreeDicePool(IRandomVariable& first, IRandomVariable& second, IRandomVariable& third)
      : sources_{first, second, third} {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    return sources_[0].get().roll() + sources_[1].get().roll() + sources_[2].get().roll();
  }

 private:
  std::array<std::reference_wrapper<IRandomVariable>, 3> sources_;
};

// Штраф: два броска источника, возвращается наименьший результат.
// Наследование виртуальное, чтобы DoubleDice мог наследовать обе роли
// с одной общей базой (проблема ромба).
class PenaltyDice : public virtual IRandomVariable {
 public:
  explicit PenaltyDice(IRandomVariable& source) : source_(source) {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    const unsigned first = source_.roll();
    const unsigned second = source_.roll();
    return first < second ? first : second;
  }

 private:
  IRandomVariable& source_;
};

// Преимущество: два броска источника, возвращается наибольший результат.
class BonusDice : public virtual IRandomVariable {
 public:
  explicit BonusDice(IRandomVariable& source) : source_(source) {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    const unsigned first = source_.roll();
    const unsigned second = source_.roll();
    return first > second ? first : second;
  }

 private:
  IRandomVariable& source_;
};

// Задание 3: множественное наследование PenaltyDice и BonusDice от одного
// и того же кубика. roll() переиспользует обе унаследованные роли, поэтому
// E[DoubleDice] = E[PenaltyDice] + E[BonusDice].
class DoubleDice : public PenaltyDice, public BonusDice {
 public:
  explicit DoubleDice(Dice& source) : IRandomVariable(), PenaltyDice(source), BonusDice(source) {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    return PenaltyDice::roll() + BonusDice::roll();
  }
};

// Вариант DoubleDice без множественного наследования: композиция.
class DoubleDiceByComposition : public IRandomVariable {
 public:
  explicit DoubleDiceByComposition(IRandomVariable& source) : penalty_(source), bonus_(source) {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    return penalty_.roll() + bonus_.roll();
  }

 private:
  PenaltyDice penalty_;
  BonusDice bonus_;
};

// Единственная реализация математического ожидания для всей иерархии.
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

// Приближённая вероятность попадания в значение value.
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

// ============ Эксперименты и запись данных ============

namespace {

constexpr unsigned kExpectationRolls = 1000000;
constexpr unsigned kRollsPerValue = 100000;

struct ExpectationRow {
  std::string group;  // hierarchy | dice100 | three6
  std::string name;   // без пробелов - для удобства разбора в Python
  double empirical;   // измеренное значение
  double theory;      // теоретическое значение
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

// Теоретические E для равновероятных исходов [1; n].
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

// Точные E для суммы трёх кубиков перебором 6^3 исходов:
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

void PrintRow(const ExpectationRow& row) {
  std::cout << "  " << std::left << std::setw(34) << row.name << std::right << " E = " << std::setw(9) << row.empirical
            << "  теория = " << row.theory << '\n';
}

void WriteExpectations(const std::string& path, const std::vector<ExpectationRow>& rows) {
  std::ofstream out(path);
  out << "# group name empirical theory\n";
  out << std::fixed << std::setprecision(6);
  for (const auto& row : rows) {
    out << row.group << ' ' << row.name << ' ' << row.empirical << ' ' << row.theory << '\n';
  }
}

void WriteDistributions(const std::string& path, unsigned lo, unsigned hi, const std::vector<double>& plain,
                        const std::vector<double>& penalty, const std::vector<double>& bonus) {
  std::ofstream out(path);
  out << "# value plain penalty bonus\n";
  out << std::fixed << std::setprecision(6);
  for (unsigned value = lo; value <= hi; ++value) {
    const std::size_t index = value - lo;
    out << value << ' ' << plain[index] << ' ' << penalty[index] << ' ' << bonus[index] << '\n';
  }
}

void WriteSingleDistribution(const std::string& path, unsigned lo, unsigned hi,
                             const std::vector<double>& probabilities) {
  std::ofstream out(path);
  out << "# value probability\n";
  out << std::fixed << std::setprecision(6);
  for (unsigned value = lo; value <= hi; ++value) {
    out << value << ' ' << probabilities[value - lo] << '\n';
  }
}

// Вывод таблицы распределения на экран (те же данные, что и в файле).
void PrintDistributionTable(const std::string& title, unsigned lo, unsigned hi, const std::vector<double>& plain,
                            const std::vector<double>& penalty, const std::vector<double>& bonus) {
  const auto old_precision = std::cout.precision();
  std::cout << '\n' << title << '\n';
  // Ширины колонок в байтах: кириллица занимает 2 байта на символ,
  // поэтому "значение" (16) и "обычный" (14) ровно вписываются в колонки.
  std::cout << std::right << std::setw(17) << "значение" << std::setw(15) << "обычный" << std::setw(15) << "штраф"
            << std::setw(15) << "бонус" << '\n';
  for (unsigned value = lo; value <= hi; ++value) {
    const std::size_t index = value - lo;
    std::cout << std::setw(17) << value << std::setw(15) << std::fixed << std::setprecision(6) << plain[index]
              << std::setw(15) << penalty[index] << std::setw(15) << bonus[index] << '\n';
  }
  std::cout << std::setprecision(static_cast<int>(old_precision));
}

// Вывод одиночного распределения (DoubleDice) на экран.
void PrintSingleDistributionTable(const std::string& title, unsigned lo, unsigned hi,
                                  const std::vector<double>& probabilities) {
  const auto old_precision = std::cout.precision();
  std::cout << '\n' << title << '\n';
  // "вероятность" - 22 байта, колонка вероятностей берётся такой же ширины.
  std::cout << std::right << std::setw(17) << "значение" << std::setw(23) << "вероятность" << '\n';
  for (unsigned value = lo; value <= hi; ++value) {
    std::cout << std::setw(17) << value << std::setw(23) << std::fixed << std::setprecision(6)
              << probabilities[value - lo] << '\n';
  }
  std::cout << std::setprecision(static_cast<int>(old_precision));
}

// --- Простые помощники вместо <filesystem>: файл должен компилироваться
// и в старых проектах Visual Studio (стандарт C++14 по умолчанию). ---

// Существует ли каталог с таким именем?
bool DirectoryExists(const std::string& path) {
#ifdef _WIN32
  struct _stat info{};
  return ::_stat(path.c_str(), &info) == 0 && (info.st_mode & S_IFDIR) != 0;
#else
  struct stat info{};
  return ::stat(path.c_str(), &info) == 0 && (info.st_mode & S_IFDIR) != 0;
#endif
}

// Создаёт один каталог; если каталог уже есть, это не ошибка.
void MakeDirectory(const std::string& path) {
#ifdef _WIN32
  _mkdir(path.c_str());
#else
  mkdir(path.c_str(), 0777);
#endif
}

// Создаёт цепочку каталогов вида "Lab1/data" по частям.
void CreateDirectories(const std::string& path) {
  std::string current;
  for (const char c : path) {
    if (c == '/' || c == '\\') {
      if (!current.empty()) {
        MakeDirectory(current);
      }
    }
    current += c;
  }
  if (!current.empty()) {
    MakeDirectory(current);
  }
}

}  // namespace

int main(int argc, char* argv[]) {
  // unitbuf: каждая строка вывода сразу попадает в консоль, а не копится
  // в буфере до конца вычислений (иначе кажется, что программа "молчит").
  std::cout << std::unitbuf;
  std::cout << "=== Лабораторная работа I. Вероятности ===\n";
  std::cout << "Вычисления занимают несколько секунд; таблицы выводятся по мере готовности.\n";

  // Каталог для данных: по умолчанию Lab1/data при запуске из корня
  // репозитория; если папки Lab1 рядом нет (программа запущена из своей
  // папки) - просто data/. Каталог можно передать первым аргументом.
  const std::string data_dir = argc > 1 ? argv[1] : (DirectoryExists("Lab1") ? "Lab1/data" : "data");
  CreateDirectories(data_dir);

  std::vector<ExpectationRow> rows;
  std::cout << std::fixed << std::setprecision(4);

  // ---------- Задача 1. Рефакторинг ----------
  std::cout << "--- Задача 1. Рефакторинг ---\n";
  std::cout << "Вычисление математических ожиданий (10^6 бросков на величину)...\n";
  {
    Dice six_sided(6, 42);
    rows.push_back({"hierarchy", "Dice[1;6]", expected_value(six_sided, kExpectationRolls), TheoreticalPlain(6)});

    Dice first(6, 101);
    Dice second(6, 211);
    Dice third(6, 307);
    ThreeDicePool pool(first, second, third);
    rows.push_back({"hierarchy", "ThreeDicePool", expected_value(pool, kExpectationRolls), 3 * TheoreticalPlain(6)});

    // Пул принимает и не-Dice компоненты (полиморфизм подтипов):
    Dice p1(6, 42);
    Dice p2(6, 1337);
    Dice p3(6, 90210);
    PenaltyDice pen1(p1);
    PenaltyDice pen2(p2);
    PenaltyDice pen3(p3);
    ThreeDicePool penalty_pool(pen1, pen2, pen3);
    rows.push_back({"hierarchy", "ThreeDicePoolFromPenalty", expected_value(penalty_pool, kExpectationRolls),
                    3 * ((6 + 1) * (2 * 6 + 1) / 36.0)});

    // Одна реализация expected_value обслуживает всю иерархию:
    Dice hundred(100, 2026);
    PenaltyDice penalty(hundred);
    BonusDice bonus(hundred);
    DoubleDice double_dice(hundred);
    DoubleDiceByComposition composed(hundred);
    rows.push_back({"hierarchy", "Dice[1;100]", expected_value(hundred, kExpectationRolls), TheoreticalPlain(100)});
    rows.push_back(
        {"hierarchy", "PenaltyDice(Dice[1;100])", expected_value(penalty, kExpectationRolls), TheoreticalPenalty(100)});
    rows.push_back(
        {"hierarchy", "BonusDice(Dice[1;100])", expected_value(bonus, kExpectationRolls), TheoreticalBonus(100)});
    rows.push_back({"hierarchy", "DoubleDice(Dice[1;100])", expected_value(double_dice, kExpectationRolls),
                    TheoreticalPenalty(100) + TheoreticalBonus(100)});
    rows.push_back({"hierarchy", "DoubleDiceByComposition", expected_value(composed, kExpectationRolls),
                    TheoreticalPenalty(100) + TheoreticalBonus(100)});
  }

  // ---------- Задача 2. Штрафы и преимущества ----------
  std::cout << "--- Задача 2. Штрафы и преимущества ---\n";
  std::cout << "Вычисление ожиданий и распределений (10^6 и 10^5 бросков)...\n";
  {
    Dice source(100, 54321);
    PenaltyDice penalty(source);
    BonusDice bonus(source);
    rows.push_back({"dice100", "plain", expected_value(source, kExpectationRolls), TheoreticalPlain(100)});
    rows.push_back({"dice100", "penalty", expected_value(penalty, kExpectationRolls), TheoreticalPenalty(100)});
    rows.push_back({"dice100", "bonus", expected_value(bonus, kExpectationRolls), TheoreticalBonus(100)});

    auto plain_dist = BuildDistribution(source, 1, 100, kRollsPerValue);
    auto penalty_dist = BuildDistribution(penalty, 1, 100, kRollsPerValue);
    auto bonus_dist = BuildDistribution(bonus, 1, 100, kRollsPerValue);
    PrintDistributionTable("Вероятности значений Dice[1;100] (обычный / штраф / бонус):", 1, 100, plain_dist,
                           penalty_dist, bonus_dist);

    Dice d1(6, 123457);
    Dice d2(6, 234569);
    Dice d3(6, 345679);
    ThreeDicePool pool(d1, d2, d3);
    PenaltyDice penalty_pool(pool);
    BonusDice bonus_pool(pool);
    const auto theory = ComputeThreeSixesTheory();
    rows.push_back({"three6", "plain", expected_value(pool, kExpectationRolls), theory.plain});
    rows.push_back({"three6", "penalty", expected_value(penalty_pool, kExpectationRolls), theory.penalty});
    rows.push_back({"three6", "bonus", expected_value(bonus_pool, kExpectationRolls), theory.bonus});

    auto plain_pool = BuildDistribution(pool, 3, 18, kRollsPerValue);
    auto penalty_pool_dist = BuildDistribution(penalty_pool, 3, 18, kRollsPerValue);
    auto bonus_pool_dist = BuildDistribution(bonus_pool, 3, 18, kRollsPerValue);
    PrintDistributionTable("Вероятности сумм ThreeDicePool = 3 x Dice[1;6] (обычный / штраф / бонус):", 3, 18,
                           plain_pool, penalty_pool_dist, bonus_pool_dist);

    WriteDistributions(data_dir + "/dice100.txt", 1, 100, plain_dist, penalty_dist, bonus_dist);
    WriteDistributions(data_dir + "/three_dice.txt", 3, 18, plain_pool, penalty_pool_dist, bonus_pool_dist);
  }

  // ---------- Задача 3. Множественное наследование ----------
  std::cout << "--- Задача 3. Множественное наследование ---\n";
  std::cout << "Вычисление ожидания и распределения DoubleDice...\n";
  {
    Dice source(100, 777);
    DoubleDice double_dice(source);
    rows.push_back({"hierarchy", "DoubleDiceFromSecondSource", expected_value(double_dice, kExpectationRolls),
                    TheoreticalPenalty(100) + TheoreticalBonus(100)});

    auto double_dist = BuildDistribution(double_dice, 2, 200, kRollsPerValue);
    PrintSingleDistributionTable("Вероятности значений DoubleDice [2;200]:", 2, 200, double_dist);
    WriteSingleDistribution(data_dir + "/double_dice.txt", 2, 200, double_dist);
  }

  // Группы выводим подряд: hierarchy, dice100, three6 (без сортировки,
  // чтобы порядок строк внутри группы сохранялся).
  std::vector<ExpectationRow> ordered;
  ordered.reserve(rows.size());
  for (const auto& group : {"hierarchy", "dice100", "three6"}) {
    for (const auto& row : rows) {
      if (row.group == group) {
        ordered.push_back(row);
      }
    }
  }

  WriteExpectations(data_dir + "/expectations.txt", ordered);

  std::cout << "\nМатематические ожидания:\n";
  std::string current_group;
  for (const auto& row : ordered) {
    if (row.group != current_group) {
      current_group = row.group;
      std::cout << (current_group == "hierarchy" ? "  [иерархия классов]\n"
                    : current_group == "dice100" ? "  [Dice[1;100]]\n"
                                                 : "  [ThreeDicePool = 3 x Dice[1;6]]\n");
    }
    PrintRow(row);
  }

  std::cout << "\nДанные для графиков записаны в " << data_dir << "/:\n"
            << "  expectations.txt  - математические ожидания (измерение и теория)\n"
            << "  dice100.txt       - вероятности значений [1;100]: обычный/штраф/бонус\n"
            << "  three_dice.txt    - вероятности сумм [3;18]: обычный/штраф/бонус\n"
            << "  double_dice.txt   - вероятности значений DoubleDice [2;200]\n"
            << "Графики: python3 " << (data_dir == "Lab1/data" ? "Lab1/plots.py" : "plots.py") << '\n';
#ifdef _WIN32
  // При запуске двойным щелчком по .exe консоль иначе закроется сразу.
  std::system("pause");
#endif
  return 0;
}
