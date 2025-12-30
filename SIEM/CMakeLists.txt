cmake_minimum_required(VERSION 3.10)
project(SIEMAgent)

set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)

# Список исходных файлов
set(SOURCES
    main.cpp
    # Заголовочные файлы будут автоматически подключены
)

# Создание исполняемого файла
add_executable(siem_agent ${SOURCES})

# Опции компиляции
target_compile_options(siem_agent PRIVATE 
    -Wall
    -Wextra
    -O2
    -pthread
)

# Связывание библиотек
target_link_libraries(siem_agent 
    pthread
)

# Включение директорий
target_include_directories(siem_agent PRIVATE
    ${CMAKE_CURRENT_SOURCE_DIR}
)

# Установочный скрипт
install(TARGETS siem_agent DESTINATION /usr/local/bin)
install(FILES config.yaml DESTINATION /etc/siem-agent/)