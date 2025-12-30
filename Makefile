# Компилятор и флаги
CXX = g++
CXXFLAGS = -Wall -Wextra -std=c++17 -g
INCLUDES = -I.

# Исходные файлы
MAIN_SRC = main.cpp
CONTAINERS_DIR = ../../Containers
CONTAINERS_SRCS = $(wildcard $(CONTAINERS_DIR)/*.cpp)

# Объектные файлы
MAIN_OBJ = main.o
CONTAINERS_OBJS = $(CONTAINERS_SRCS:$(CONTAINERS_DIR)/%.cpp=$(CONTAINERS_DIR)/%.o)
OBJS = $(MAIN_OBJ) $(CONTAINERS_OBJS)

# Имя исполняемого файла
TARGET = program

# Основная цель
$(TARGET): $(OBJS)
	$(CXX) $(CXXFLAGS) -o $(TARGET) $(OBJS)

# Компиляция main.cpp
main.o: main.cpp
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c main.cpp -o main.o

# Компиляция файлов из Containers
$(CONTAINERS_DIR)/%.o: $(CONTAINERS_DIR)/%.cpp $(CONTAINERS_DIR)/%.h
	$(CXX) $(CXXFLAGS) $(INCLUDES) -c $< -o $@

# Очистка
clean:
	rm -f $(TARGET) $(OBJS)

# Пересборка
rebuild: clean $(TARGET)

# Запуск программы
run: $(TARGET)
	./$(TARGET)

# Отладочная информация
debug: CXXFLAGS += -DDEBUG -O0
debug: $(TARGET)

# Профилировка
profile: CXXFLAGS += -pg
profile: $(TARGET)

# Установка флагов оптимизации
release: CXXFLAGS += -O2 -DNDEBUG
release: $(TARGET)

# Фоновая цель
.PHONY: clean rebuild run debug profile release