// Система классов для моделирования случайных величин с дискретным набором состояний
// (лабораторная работа I. Вероятности).
#pragma once
#ifndef PROBABILITY_PROBABILITY_HPP_
#define PROBABILITY_PROBABILITY_HPP_

#include <array>
#include <functional>
#include <random>

// Абстрактная база иерархии: случайная величина с дискретным набором состояний.
// Единственный интерфейс - метод roll(), возвращающий очередной исход.
// Имя начинается с "I" по конвенции репозитория для абстрактных классов.
class IRandomVariable {
 public:
  IRandomVariable() = default;
  virtual ~IRandomVariable() = default;

  // Очередной бросок: исход конкретной случайной величины.
  // Имя метода задано условием лабораторной работы.
  virtual unsigned roll() = 0;  // NOLINT(readability-identifier-naming)
};

// Кубик: случайная величина с равновероятными исходами 1..max.
// Реализует весь RNG-код (движок и распределение), который переиспользуется
// остальными классами иерархии через ссылку на базу.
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
// Компоненты задаются через базовый класс иерархии, поэтому пул работает
// с любым классом, реализующим метод roll() (полиморфизм подтипов),
// а не только с Dice. Код кубика при этом переиспользуется: пул не хранит
// собственные движки и распределения, он лишь складывает броски компонент.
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

// Штраф: два броска исходной величины, возвращается наименьший результат.
// Наследование от IRandomVariable виртуальное, чтобы DoubleDice (задание 3)
// мог наследовать и PenaltyDice, и BonusDice, имея одну общую базу.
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

// Преимущество: два броска исходной величины, возвращается наибольший результат.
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

// Задание 3. Множественное наследование: класс наследует и PenaltyDice, и BonusDice.
// Проблема ромба решена виртуальным наследованием IRandomVariable: обе базы
// создаются от одной и той же случайной величины (конструктор DoubleDice(Dice&)).
// roll() объединяет обе унаследованные роли: штрафный и бонусный броски,
// поэтому E[DoubleDice] = E[PenaltyDice] + E[BonusDice].
class DoubleDice : public PenaltyDice, public BonusDice {
 public:
  explicit DoubleDice(Dice& source) : IRandomVariable(), PenaltyDice(source), BonusDice(source) {
  }

  unsigned roll() override {  // NOLINT(readability-identifier-naming)
    return PenaltyDice::roll() + BonusDice::roll();
  }
};

// Вариант DoubleDice без множественного наследования: композиция.
// Поведение идентично DoubleDice, но иерархия плоская.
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

// Единственная реализация оценки математического ожидания для всей иерархии:
// принимает ссылку на абстрактную базу, работает с любым классом, реализующим roll().
double expected_value(IRandomVariable& d, unsigned number_of_rolls = 1);  // NOLINT(readability-identifier-naming)

// Приближённая вероятность попадания в значение value при number_of_rolls бросках.
// Тип параметра обобщён с Dice& до IRandomVariable&, чтобы функцию можно было
// применять к PenaltyDice, BonusDice, DoubleDice и другим производным классам.
// NOLINTNEXTLINE(readability-identifier-naming)
double value_probability(unsigned value, IRandomVariable& d, unsigned number_of_rolls = 1);

#endif  // PROBABILITY_PROBABILITY_HPP_
