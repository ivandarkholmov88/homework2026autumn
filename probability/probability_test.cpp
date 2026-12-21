#define CATCH_CONFIG_MAIN
#include "probability.hpp"

#include <catch.hpp>
#include <type_traits>

#include "probability.hpp"  // check include guards

TEST_CASE("Hierarchy", "[Probability]") {
  static_assert(std::is_abstract<IRandomVariable>::value, "IRandomVariable must be abstract");
  static_assert(!std::is_abstract<Dice>::value, "Dice must be concrete");
  static_assert(std::is_base_of<IRandomVariable, Dice>::value, "Dice must derive from IRandomVariable");
  static_assert(std::is_base_of<IRandomVariable, ThreeDicePool>::value,
                "ThreeDicePool must derive from IRandomVariable");
  static_assert(std::is_base_of<IRandomVariable, PenaltyDice>::value, "PenaltyDice must derive from IRandomVariable");
  static_assert(std::is_base_of<IRandomVariable, BonusDice>::value, "BonusDice must derive from IRandomVariable");
  static_assert(std::is_base_of<PenaltyDice, DoubleDice>::value, "DoubleDice must derive from PenaltyDice");
  static_assert(std::is_base_of<BonusDice, DoubleDice>::value, "DoubleDice must derive from BonusDice");
  static_assert(std::is_base_of<IRandomVariable, DoubleDiceByComposition>::value,
                "DoubleDiceByComposition must derive from IRandomVariable");
  static_assert(!std::is_abstract<DoubleDice>::value, "DoubleDice must be concrete");
}

TEST_CASE("DiceProducesValuesInRange", "[Probability]") {
  Dice d(6, 2024);
  for (unsigned i = 0; i < 1000; ++i) {
    const unsigned value = d.roll();
    REQUIRE(value >= 1);
    REQUIRE(value <= 6);
  }
}

TEST_CASE("DiceIsDeterministicForSameSeed", "[Probability]") {
  Dice first(6, 42);
  Dice second(6, 42);
  for (unsigned i = 0; i < 100; ++i) {
    REQUIRE(first.roll() == second.roll());
  }
}

TEST_CASE("ThreeDicePoolSumsItsComponents", "[Probability]") {
  // Пул из одних и тех же кубиков даёт ровно сумму бросков компонент.
  Dice a1(6, 101);
  Dice b1(6, 211);
  Dice c1(6, 307);
  Dice a2(6, 101);
  Dice b2(6, 211);
  Dice c2(6, 307);
  ThreeDicePool pool(a1, b1, c1);
  for (unsigned i = 0; i < 100; ++i) {
    const unsigned value = pool.roll();
    REQUIRE(value == a2.roll() + b2.roll() + c2.roll());
    REQUIRE(value >= 3);
    REQUIRE(value <= 18);
  }
}

TEST_CASE("ExpectedValueOfFairDie", "[Probability]") {
  Dice d(6, 7);
  REQUIRE(expected_value(d, 1000000) == Approx(3.5).margin(0.05));
}

TEST_CASE("ExpectedValueOfThreeDicePool", "[Probability]") {
  Dice a(6, 123457);
  Dice b(6, 234569);
  Dice c(6, 345679);
  ThreeDicePool pool(a, b, c);
  REQUIRE(expected_value(pool, 1000000) == Approx(10.5).margin(0.08));
}

TEST_CASE("SingleExpectedValueForWholeHierarchy", "[Probability]") {
  // Одна реализация expected_value принимает ссылку на базу и работает
  // со всеми классами иерархии, включая DoubleDice (иначе конверсия
  // в IRandomVariable& была бы неоднозначной без виртуального наследования).
  Dice d(100, 5);
  ThreeDicePool pool(d, d, d);
  PenaltyDice penalty(d);
  BonusDice bonus(d);
  DoubleDice double_dice(d);
  DoubleDiceByComposition composed(d);
  REQUIRE(expected_value(d, 100) > 0.0);
  REQUIRE(expected_value(pool, 100) > 0.0);
  REQUIRE(expected_value(penalty, 100) > 0.0);
  REQUIRE(expected_value(bonus, 100) > 0.0);
  REQUIRE(expected_value(double_dice, 100) > 0.0);
  REQUIRE(expected_value(composed, 100) > 0.0);
}

TEST_CASE("ValueProbabilityOfFairDie", "[Probability]") {
  Dice d(6, 3);
  double sum = 0.0;
  for (unsigned value = 1; value <= 6; ++value) {
    const double p = value_probability(value, d, 600000);
    REQUIRE(p == Approx(1.0 / 6.0).margin(0.01));
    sum += p;
  }
  REQUIRE(sum == Approx(1.0).margin(0.01));
}

TEST_CASE("ValueProbabilityOutsideSupportIsZero", "[Probability]") {
  Dice d(6, 3);
  REQUIRE(value_probability(7, d, 10000) == 0.0);
  REQUIRE(value_probability(0, d, 10000) == 0.0);
}

TEST_CASE("ZeroNumberOfRollsGivesZero", "[Probability]") {
  Dice d(6, 3);
  REQUIRE(expected_value(d, 0) == 0.0);
  REQUIRE(value_probability(1, d, 0) == 0.0);
}

TEST_CASE("PenaltyAndBonusShiftExpectation", "[Probability]") {
  Dice d(100, 77);
  PenaltyDice penalty(d);
  BonusDice bonus(d);
  const double plain = expected_value(d, 200000);
  const double pen = expected_value(penalty, 200000);
  const double bon = expected_value(bonus, 200000);
  REQUIRE(pen < plain);
  REQUIRE(plain < bon);
  REQUIRE(pen == Approx(33.835).margin(0.5));
  REQUIRE(bon == Approx(67.165).margin(0.5));
}

TEST_CASE("PenaltyAndBonusShiftProbabilities", "[Probability]") {
  Dice d(100, 99);
  PenaltyDice penalty(d);
  BonusDice bonus(d);
  constexpr unsigned kRolls = 200000;
  REQUIRE(value_probability(1, penalty, kRolls) > value_probability(1, d, kRolls));
  REQUIRE(value_probability(1, d, kRolls) > value_probability(1, bonus, kRolls));
  REQUIRE(value_probability(100, bonus, kRolls) > value_probability(100, d, kRolls));
  REQUIRE(value_probability(100, d, kRolls) > value_probability(100, penalty, kRolls));
}

TEST_CASE("ThreeDicePoolAcceptsAnyRollableComponents", "[Probability]") {
  // Пул работает с любыми классами, реализующими roll(), а не только с Dice.
  Dice d1(6, 101);
  Dice d2(6, 211);
  Dice d3(6, 307);
  PenaltyDice p1(d1);
  PenaltyDice p2(d2);
  PenaltyDice p3(d3);
  ThreeDicePool pool(p1, p2, p3);
  for (unsigned i = 0; i < 1000; ++i) {
    const unsigned value = pool.roll();
    REQUIRE(value >= 3);
    REQUIRE(value <= 18);
  }
  // E[min двух бросков d6] = 91/36, умноженное на три компонента.
  REQUIRE(expected_value(pool, 200000) == Approx(3 * 91.0 / 36.0).margin(0.2));
}

TEST_CASE("DoubleDiceCombinesPenaltyAndBonus", "[Probability]") {
  Dice d(100, 123);
  DoubleDice double_dice(d);
  for (unsigned i = 0; i < 1000; ++i) {
    const unsigned value = double_dice.roll();
    REQUIRE(value >= 2);
    REQUIRE(value <= 200);
  }
  // E[DoubleDice] = E[PenaltyDice] + E[BonusDice] = 101.
  REQUIRE(expected_value(double_dice, 200000) == Approx(101.0).margin(0.5));
}

TEST_CASE("DoubleDiceMatchesCompositionImplementation", "[Probability]") {
  Dice source_mi(100, 2024);
  Dice source_composition(100, 2024);
  DoubleDice by_mi(source_mi);
  DoubleDiceByComposition by_composition(source_composition);
  for (unsigned i = 0; i < 100; ++i) {
    REQUIRE(by_mi.roll() == by_composition.roll());
  }
}
