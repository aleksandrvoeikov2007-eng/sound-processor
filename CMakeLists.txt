cmake_minimum_required(VERSION 3.16)
project(sound_processor CXX)

# стандарт C++17, расширения компилятора отключены
set(CMAKE_CXX_STANDARD 17)
set(CMAKE_CXX_STANDARD_REQUIRED ON)
set(CMAKE_CXX_EXTENSIONS OFF)

# исходники приложения без main.cpp — используются и в основном таргете и в тестах
set(SOUND_PROCESSOR_SOURCES
    src/waveform.cpp
    src/wav_io.cpp
    src/parser.cpp
    src/filters.cpp
    src/pipeline.cpp
    src/application.cpp
)

# заголовочные файлы — перечислены явно чтобы IDE их видела в проекте
set(SOUND_PROCESSOR_HEADERS
    include/waveform.h
    include/wav_io.h
    include/parser.h
    include/filters.h
    include/pipeline.h
    include/application.h
)

# основной исполняемый файл; main.cpp добавляется отдельно
add_executable(sound_processor
    src/main.cpp
    ${SOUND_PROCESSOR_SOURCES}
    ${SOUND_PROCESSOR_HEADERS}
)

target_include_directories(sound_processor
    PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include
)

# включаем все основные предупреждения компилятора
target_compile_options(sound_processor PRIVATE
    -Wall -Wextra -Wpedantic -Wshadow
)

include(CTest)
option(SOUND_PROCESSOR_REQUIRE_TESTS "Завершить конфигурацию ошибкой без Catch2 3" OFF)
option(SOUND_PROCESSOR_SANITIZERS "Включить ASan и UBSan" OFF)

if(SOUND_PROCESSOR_SANITIZERS)
    if(NOT CMAKE_CXX_COMPILER_ID MATCHES "GNU|Clang")
        message(FATAL_ERROR "Санитайзеры настроены только для GCC/Clang.")
    endif()
    target_compile_options(sound_processor PRIVATE -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer)
    target_link_options(sound_processor PRIVATE -fsanitize=address,undefined,float-cast-overflow)
endif()

if(BUILD_TESTING)
    find_package(Catch2 3 QUIET)
endif()
if(SOUND_PROCESSOR_REQUIRE_TESTS AND (NOT BUILD_TESTING OR NOT Catch2_FOUND))
    message(FATAL_ERROR "Требуются BUILD_TESTING=ON и установленный Catch2 3.")
endif()

if(BUILD_TESTING AND Catch2_FOUND)
    # таргет с модульными тестами; подключает те же исходники что и основной таргет
    add_executable(test_sound_processor
        tests/test_parser.cpp
        tests/test_waveform.cpp
        tests/test_filters.cpp
        tests/test_pipeline.cpp
        tests/test_wav_io.cpp
        tests/test_regressions.cpp
        ${SOUND_PROCESSOR_SOURCES}
        ${SOUND_PROCESSOR_HEADERS}
    )

    target_include_directories(test_sound_processor
        PRIVATE ${CMAKE_CURRENT_SOURCE_DIR}/include
    )

    target_link_libraries(test_sound_processor
        PRIVATE Catch2::Catch2WithMain
    )

    target_compile_options(test_sound_processor PRIVATE
        -Wall -Wextra -Wpedantic
    )

    if(SOUND_PROCESSOR_SANITIZERS)
        target_compile_options(test_sound_processor PRIVATE -fsanitize=address,undefined,float-cast-overflow -fno-omit-frame-pointer)
        target_link_options(test_sound_processor PRIVATE -fsanitize=address,undefined,float-cast-overflow)
    endif()
    include(Catch)
    catch_discover_tests(test_sound_processor)
    find_package(Python3 COMPONENTS Interpreter REQUIRED)
    add_test(NAME cli_integration COMMAND ${Python3_EXECUTABLE}
        ${CMAKE_CURRENT_SOURCE_DIR}/tests/test_cli.py $<TARGET_FILE:sound_processor>)
elseif(BUILD_TESTING)
    message(STATUS "Catch2 не найден - таргет test_sound_processor не будет собран.")
    message(STATUS "Установите Catch2 версии 3 и укажите CMAKE_PREFIX_PATH.")
endif()
