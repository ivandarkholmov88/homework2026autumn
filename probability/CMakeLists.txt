set(PROBABILITY_SRC probability.cpp)

add_executable(probability_test ${PROBABILITY_SRC} probability_test.cpp)
add_executable(probability_demo ${PROBABILITY_SRC} demo.cpp)

# Однофайловая версия проекта: весь код + запись данных для графиков в data/*.txt.
add_executable(probability_lab lab.cpp)
