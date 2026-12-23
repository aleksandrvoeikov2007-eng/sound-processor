#include "pipeline.h"

#include <stdexcept>
#include <iostream>

namespace SoundProcessor
{

// добавляет фильтр в конец цепочки; пайплайн становится владельцем объекта
void Pipeline::addFilter(std::unique_ptr<IFilter> filter)
{
    if (filter == nullptr)
        throw std::invalid_argument("Pipeline::addFilter: нельзя добавить nullptr.");

    _filters.push_back(std::move(filter)); // передаём владение в вектор
}

// последовательно вызывает apply() каждого фильтра; при ошибке останавливается
FilterState Pipeline::apply(Waveform* waveform) const
{
    for (const auto& filter : _filters)
    {
        FilterState state = filter->apply(waveform); // виртуальный вызов — паттерн "Стратегия"

        if (state != FilterState::ok)
        {
            // сообщаем какой именно фильтр упал и останавливаем цепочку
            std::cerr << "Фильтр " << filter->name()
                      << " вернул ошибку (код: " << static_cast<int>(state) << ").\n";
            return state;
        }
    }

    return FilterState::ok;
}

// возвращает указатель на фильтр по индексу; не передаёт владение
const IFilter* Pipeline::filterAt(std::size_t index) const
{
    if (index >= _filters.size())
        throw std::out_of_range("Pipeline::filterAt: индекс за пределами цепочки.");

    return _filters[index].get(); // get() не передаёт владение
}

// добавляет пару (имя -> продюсер) в реестр; перезапишет если имя уже есть
void CmdLineArgs2PipelineConverter::registerFilterProducer(
    const std::string& filterName, FilterProducer producer)
{
    _producerRegistry[filterName] = producer;
}

// ищет продюсер по имени из дескриптора и создаёт объект фильтра
std::unique_ptr<IFilter> CmdLineArgs2PipelineConverter::produceFilter(
    const FilterDescriptor& descriptor) const
{
    auto registryIterator = _producerRegistry.find(descriptor.filterName);

    if (registryIterator == _producerRegistry.end()) // find вернул end() — не нашли
        throw std::invalid_argument(
            "Неизвестный фильтр: " + descriptor.filterName +
            ". Проверьте правильность названия.");

    FilterProducer producer = registryIterator->second; // second — значение в map

    if (producer == nullptr)
        throw std::logic_error("Продюсер для фильтра " + descriptor.filterName + " равен nullptr.");

    return producer(descriptor); // вызываем фабричную функцию
}

// перебирает дескрипторы, создаёт фильтры и складывает их в пайплайн
Pipeline CmdLineArgs2PipelineConverter::buildPipeline(
    const std::vector<FilterDescriptor>& filterDescriptors) const
{
    Pipeline pipeline;

    for (const FilterDescriptor& descriptor : filterDescriptors)
    {
        std::unique_ptr<IFilter> filter = produceFilter(descriptor); // может бросить исключение

        if (filter == nullptr)
            throw std::runtime_error("Не удалось создать фильтр " + descriptor.filterName);

        pipeline.addFilter(std::move(filter)); // передаём владение пайплайну
    }

    return pipeline; // NRVO — лишнего копирования не будет
}

} // namespace SoundProcessor
