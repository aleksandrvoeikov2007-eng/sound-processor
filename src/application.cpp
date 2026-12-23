#include "application.h"
#include "filters.h"

#include <iostream>
#include <stdexcept>

namespace SoundProcessor
{

// регистрирует все стандартные фильтры; ключ — строка после -f в командной строке
void Application::configure()
{
    _converter.registerFilterProducer("ampl", FilterProducers::createAmplFilter);
    _converter.registerFilterProducer("normalize", FilterProducers::createNormalizeFilter);
    _converter.registerFilterProducer("silence", FilterProducers::createSilenceFilter);
    _converter.registerFilterProducer("timestretch", FilterProducers::createTimestretchFilter);
    _converter.registerFilterProducer("lowpass", FilterProducers::createLowpassFilter);
    _converter.registerFilterProducer("generator", FilterProducers::createGeneratorFilter); // sin/am/fm
}

// разбирает аргументы и решает: показать справку, сообщить об ошибке или запустить обработку
int Application::start(int argc, char* argv[])
{
    ArgsParser parser;
    ArgsParser::Result parseResult = parser.parse(argc, argv);

    if (parseResult == ArgsParser::Result::noArgs)
    {
        ArgsParser::printHelp(argc > 0 ? argv[0] : "sound_processor");
        return 0; // показали справку — это не ошибка
    }

    if (parseResult == ArgsParser::Result::badArgs)
    {
        std::cerr << "Используйте программу без аргументов для вывода справки.\n";
        return 1;
    }

    return runProcessing(parser);
}

// выполняет четыре этапа: пайплайн -> чтение WAV -> применение -> запись
// каждый этап защищён отдельным try/catch для точного определения места ошибки
int Application::runProcessing(const ArgsParser& parser)
{
    // Этап 1: строим пайплайн из дескрипторов
    // ловим invalid_argument — ошибки конфигурации фильтров
    Pipeline pipeline;
    try
    {
        pipeline = _converter.buildPipeline(parser.getFilterDescriptors());
    }
    catch (const std::invalid_argument& error)
    {
        std::cerr << "Ошибка конфигурации фильтров: " << error.what() << "\n";
        return 1;
    }

    // Этап 2: читаем входной WAV-файл
    // если -i не передан — начинаем с пустого Waveform (нормально для генераторов)
    Waveform waveform;
    if (parser.hasInputFile())
    {
        try
        {
            WavReader reader(parser.getInputFilePath());
            waveform = reader.read();
        }
        catch (const std::runtime_error& error)
        {
            std::cerr << "Ошибка чтения входного файла: " << error.what() << "\n";
            return 1;
        }
    }

    // Этап 3: применяем пайплайн
    // apply() не бросает исключений — возвращает FilterState
    if (!pipeline.isEmpty())
    {
        FilterState state = pipeline.apply(&waveform);
        if (state != FilterState::ok)
        {
            std::cerr << "Ошибка применения пайплайна (код: "
                      << static_cast<int>(state) << ").\n";
            return 1;
        }
    }

    // Этап 4: записываем результат
    // если -o не передан — результат не сохраняется, предупреждаем пользователя
    if (parser.hasOutputFile())
    {
        try
        {
            WavWriter writer(parser.getOutputFilePath());
            writer.write(waveform);
            std::cout << "Готово. Записан файл: " << parser.getOutputFilePath()
                      << " (" << waveform.sampleCount() << " отсчётов, "
                      << waveform.durationSec() << " сек)\n";
        }
        catch (const std::runtime_error& error)
        {
            std::cerr << "Ошибка записи выходного файла: " << error.what() << "\n";
            return 1;
        }
    }
    else
    {
        std::cerr << "Предупреждение: выходной файл не указан (-o), результат не сохранён.\n";
    }

    return 0;
}

} // namespace SoundProcessor
