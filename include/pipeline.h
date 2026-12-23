#ifndef SOUND_PROCESSOR_INCLUDE_PIPELINE_H_
#define SOUND_PROCESSOR_INCLUDE_PIPELINE_H_

#include "filters.h"
#include "parser.h"

#include <vector>
#include <memory>
#include <map>
#include <string>

namespace SoundProcessor
{

// Цепочка фильтров, владеющая ими через unique_ptr
// Копирование запрещено; перемещение разрешено — для возврата из buildPipeline()
class Pipeline
{
public:
    Pipeline() = default;
    ~Pipeline() = default;

    Pipeline(const Pipeline&) = delete; // уникальное владение фильтрами
    Pipeline& operator=(const Pipeline&) = delete;
    Pipeline(Pipeline&&) noexcept = default;
    Pipeline& operator=(Pipeline&&) noexcept = default;

public:
    void addFilter(std::unique_ptr<IFilter> filter); // передаёт владение пайплайну

    // последовательно вызывает apply() у каждого фильтра; останавливается при ошибке
    [[nodiscard]] FilterState apply(Waveform* waveform) const;

    std::size_t filterCount() const { return _filters.size(); }
    bool isEmpty() const { return _filters.empty(); }

    const IFilter* filterAt(std::size_t index) const; // для тестов; без передачи владения

private:
    std::vector<std::unique_ptr<IFilter>> _filters; // фильтры в порядке применения
};

// Преобразует список FilterDescriptor в Pipeline
// Хранит реестр {имя фильтра -> фабричная функция} — паттерн "Фабрика + реестр"
// Изолирует парсер от фильтров: ни один не знает о существовании другого
class CmdLineArgs2PipelineConverter
{
public:
    CmdLineArgs2PipelineConverter() = default;
    ~CmdLineArgs2PipelineConverter() = default;

    CmdLineArgs2PipelineConverter(const CmdLineArgs2PipelineConverter&) = delete;
    CmdLineArgs2PipelineConverter& operator=(const CmdLineArgs2PipelineConverter&) = delete;

public:
    // регистрирует продюсер для заданного имени фильтра; вызывается в configure()
    void registerFilterProducer(const std::string& filterName, FilterProducer producer);

    // строит Pipeline из дескрипторов; бросает исключение при неизвестном фильтре
    [[nodiscard]] Pipeline buildPipeline(
        const std::vector<FilterDescriptor>& filterDescriptors) const;

private:
    // ищет продюсер по имени и вызывает его; вся логика реестра скрыта здесь
    [[nodiscard]] std::unique_ptr<IFilter> produceFilter(
        const FilterDescriptor& descriptor) const;

    std::map<std::string, FilterProducer> _producerRegistry; // имя -> фабричная функция
};

} // namespace SoundProcessor

#endif // SOUND_PROCESSOR_INCLUDE_PIPELINE_H_
