#include "parser.h"

#include <iostream>

namespace SoundProcessor
{

// проходит по argv и заполняет поля класса; сбрасывает старые результаты перед разбором
ArgsParser::Result ArgsParser::parse(int argc, char* argv[])
{
    // сбрасываем результаты на случай повторного вызова
    _inputFilePath.clear();
    _outputFilePath.clear();
    _filterDescriptors.clear();

    if (argc <= 1)
        return Result::noArgs; // только имя программы — аргументов нет

    int argIndex = 1; // argv[0] — имя программы, начинаем с 1
    while (argIndex < argc)
    {
        std::string currentToken(argv[argIndex]);

        if (currentToken == "-i")
        {
            ++argIndex;
            if (argIndex >= argc)
            {
                std::cerr << "Ошибка: после флага -i ожидается путь к входному файлу.\n";
                return Result::badArgs;
            }
            _inputFilePath = argv[argIndex]; // сохраняем путь к входному файлу
        }
        else if (currentToken == "-o")
        {
            ++argIndex;
            if (argIndex >= argc)
            {
                std::cerr << "Ошибка: после флага -o ожидается путь к выходному файлу.\n";
                return Result::badArgs;
            }
            _outputFilePath = argv[argIndex]; // сохраняем путь к выходному файлу
        }
        else if (currentToken == "-f")
        {
            ++argIndex;
            if (argIndex >= argc)
            {
                std::cerr << "Ошибка: после флага -f ожидается название фильтра.\n";
                return Result::badArgs;
            }

            FilterDescriptor descriptor;
            descriptor.filterName = argv[argIndex]; // первый токен после -f — имя фильтра
            ++argIndex;

            // собираем параметры до следующего флага или конца массива
            while (argIndex < argc)
            {
                std::string nextToken(argv[argIndex]);
                if (nextToken == "-i" || nextToken == "-o" || nextToken == "-f")
                    break; // встретили новый флаг — параметры текущего фильтра закончились
                descriptor.params.push_back(nextToken);
                ++argIndex;
            }

            _filterDescriptors.push_back(std::move(descriptor));
            continue; // argIndex уже на следующем флаге — не двигаем его в конце цикла
        }
        else
        {
            std::cerr << "Ошибка: неизвестный флаг " << currentToken << "\n";
            return Result::badArgs;
        }

        ++argIndex; // для -i и -o; -f использует continue выше
    }

    return Result::ok;
}

// выводит инструкцию по использованию программы и список фильтров
void ArgsParser::printHelp(const std::string& programName)
{
    std::cout
        << "Использование:\n"
        << " " << programName << " [-i входной_файл.wav] [-o выходной_файл.wav] "
                                  "[-f фильтр [параметры...]] ...\n\n"
        << "Флаги:\n"
        << " -i <файл> Входной WAV-файл (PCM, моно, 44100 Гц, 16 бит)\n"
        << " -o <файл> Выходной WAV-файл\n"
        << " -f <фильтр> Применить фильтр (можно указывать несколько раз)\n\n"
        << "Доступные фильтры:\n"
        << " ampl <factor> Изменение амплитуды (factor >= 0)\n"
        << " normalize [peak] Нормализация (peak: 0..1, по умолч. 1)\n"
        << " silence <sec|ms> <start> <end> Вставка тишины\n"
        << " timestretch <factor> Изменение длительности (factor > 0)\n"
        << " lowpass <window_size> Фильтр нижних частот (нечётный размер)\n"
        << " generator sin <freq_hz> <duration_ms> Генератор синусоиды\n"
        << " generator am <ampl> <carrier_hz> <mod_hz> <depth> <dur_ms>\n"
        << " Генератор AM-сигнала\n"
        << " generator fm <ampl> <carrier_hz> <mod_hz> <deviation_hz> <dur_ms>\n"
        << " Генератор FM-сигнала\n\n"
        << "Примеры:\n"
        << " " << programName << " -i in.wav -o out.wav -f ampl 0.8\n"
        << " " << programName << " -o out.wav -f generator sin 440 2000 -f ampl 1.1\n";
}

} // namespace SoundProcessor
