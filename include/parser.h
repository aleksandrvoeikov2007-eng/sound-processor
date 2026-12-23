#ifndef SOUND_PROCESSOR_INCLUDE_PARSER_H_
#define SOUND_PROCESSOR_INCLUDE_PARSER_H_

#include <vector>
#include <string>

namespace SoundProcessor
{

// Текстовое описание одного фильтра из командной строки
// Парсер не интерпретирует параметры — хранит их как строки
// Интерпретацией занимается CmdLineArgs2PipelineConverter
struct FilterDescriptor
{
    std::string filterName; // токен после флага -f
    std::vector<std::string> params; // остальные токены до следующего флага
};

// Разбирает argc/argv на составляющие: пути к файлам и список дескрипторов фильтров
// Не создаёт объекты фильтров и не проверяет числовые параметры — только текст
class ArgsParser
{
public:
    enum class Result
    {
        ok, // разбор успешен
        noArgs, // аргументов нет — нужно показать справку
        badArgs // неверная структура аргументов
    };

public:
    ArgsParser() = default;

    [[nodiscard]] Result parse(int argc, char* argv[]); // заполняет поля класса

    const std::string& getInputFilePath() const { return _inputFilePath; }
    const std::string& getOutputFilePath() const { return _outputFilePath; }
    const std::vector<FilterDescriptor>& getFilterDescriptors() const { return _filterDescriptors; }

    bool hasInputFile() const { return !_inputFilePath.empty(); }
    bool hasOutputFile() const { return !_outputFilePath.empty(); }

    static void printHelp(const std::string& programName); // выводит справку в stdout

private:
    std::string _inputFilePath;
    std::string _outputFilePath;
    std::vector<FilterDescriptor> _filterDescriptors;
};

} // namespace SoundProcessor

#endif // SOUND_PROCESSOR_INCLUDE_PARSER_H_
