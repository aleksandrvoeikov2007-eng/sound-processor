#ifndef SOUND_PROCESSOR_INCLUDE_FILTERS_H_
#define SOUND_PROCESSOR_INCLUDE_FILTERS_H_

#include "waveform.h"
#include "parser.h"

#include <string>
#include <memory>

namespace SoundProcessor
{

// Статус применения фильтра — возвращается из apply() вместо исключений
enum class FilterState
{
    ok, // фильтр отработал успешно
    nullInput, // передан nullptr вместо Waveform
    badParams, // недопустимые параметры во время выполнения
    emptyInput // входной сигнал пуст
};

// Абстрактный базовый класс всех фильтров — паттерн "Стратегия"
// Pipeline работает только через этот интерфейс, не зная конкретных типов
// Виртуальный деструктор обязателен — объекты удаляются через IFilter*
class IFilter
{
public:
    virtual ~IFilter() = default;

    [[nodiscard]] virtual FilterState apply(Waveform* waveform) = 0; // изменяет сигнал на месте
    virtual std::string name() const = 0; // имя для сообщений об ошибках
};

// Умножает каждый отсчёт на коэффициент; результат ограничивается clamp
// Вызов: -f ampl <factor> (factor >= 0)
class AmplFilter : public IFilter
{
public:
    explicit AmplFilter(double amplitudeFactor);
    ~AmplFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "ampl"; }

    double amplitudeFactor() const { return _amplitudeFactor; }

private:
    double _amplitudeFactor;
};

// Масштабирует сигнал так, чтобы максимальный отсчёт достиг peak * 32767
// Вызов: -f normalize [peak] (peak в [0,1], по умолчанию 1.0)
class NormalizeFilter : public IFilter
{
public:
    explicit NormalizeFilter(double targetPeak = 1.0);
    ~NormalizeFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "normalize"; }

    double targetPeak() const { return _targetPeak; }

private:
    double _targetPeak;
};

// Вставляет нулевые отсчёты между двумя временными точками; хвост сдвигается вправо
// Вызов: -f silence <sec|ms> <start> <end>
class SilenceFilter : public IFilter
{
public:
    enum class TimeUnit { seconds, milliseconds };

    SilenceFilter(TimeUnit unit, double startTime, double endTime);
    ~SilenceFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "silence"; }

private:
    TimeUnit _unit;
    double _startTime;
    double _endTime;
};

// Изменяет длительность сигнала через линейную интерполяцию
// Вызов: -f timestretch <factor> (factor > 0)
class TimestretchFilter : public IFilter
{
public:
    explicit TimestretchFilter(double stretchFactor);
    ~TimestretchFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "timestretch"; }

    double stretchFactor() const { return _stretchFactor; }

private:
    double _stretchFactor;
};

// Сглаживает сигнал скользящим средним по окну нечётного размера
// На краях сигнала недостающие отсчёты заменяются крайними значениями
// Вызов: -f lowpass <window_size> (нечётное, >= 1)
class LowpassFilter : public IFilter
{
public:
    explicit LowpassFilter(int windowSize);
    ~LowpassFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "lowpass"; }

    int windowSize() const { return _windowSize; }

private:
    int _windowSize;
};

// Общий предок генераторов. Генераторы игнорируют входной сигнал
// и полностью перезаписывают Waveform — можно использовать без флага -i
class AbstractGeneratorFilter : public IFilter
{
public:
    ~AbstractGeneratorFilter() override = default;
};

// Генерирует синусоиду: s[i] = clamp(32767 * sin(2*pi*freq*t))
// Вызов: -f generator sin <frequency_hz> <duration_ms>
class SinGeneratorFilter : public AbstractGeneratorFilter
{
public:
    SinGeneratorFilter(double frequencyHz, double durationMs);
    ~SinGeneratorFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "generator sin"; }

private:
    double _frequencyHz;
    double _durationMs;
};

// Генерирует AM-сигнал: несущая, чья амплитуда модулируется второй синусоидой
// Вызов: -f generator am <amplitude> <carrier_hz> <mod_hz> <depth> <duration_ms>
class AmGeneratorFilter : public AbstractGeneratorFilter
{
public:
    AmGeneratorFilter(double amplitude, double carrierHz,
                      double modulationHz, double modulationDepth,
                      double durationMs);
    ~AmGeneratorFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "generator am"; }

private:
    double _amplitude;
    double _carrierHz;
    double _modulationHz;
    double _modulationDepth;
    double _durationMs;
};

// Генерирует FM-сигнал: несущая, чья мгновенная частота отклоняется по синусоиде
// Вызов: -f generator fm <amplitude> <carrier_hz> <mod_hz> <deviation_hz> <duration_ms>
class FmGeneratorFilter : public AbstractGeneratorFilter
{
public:
    FmGeneratorFilter(double amplitude, double carrierHz,
                      double modulationHz, double deviationHz,
                      double durationMs);
    ~FmGeneratorFilter() override = default;

    [[nodiscard]] FilterState apply(Waveform* waveform) override;
    std::string name() const override { return "generator fm"; }

private:
    double _amplitude;
    double _carrierHz;
    double _modulationHz;
    double _deviationHz;
    double _durationMs;
};

// Указатель на фабричную функцию — тип значений в реестре продюсеров
using FilterProducer = std::unique_ptr<IFilter> (*)(const FilterDescriptor&);

// Фабричные функции: разбирают текстовые параметры дескриптора и создают объект фильтра
namespace FilterProducers
{
    std::unique_ptr<IFilter> createAmplFilter(const FilterDescriptor& descriptor);
    std::unique_ptr<IFilter> createNormalizeFilter(const FilterDescriptor& descriptor);
    std::unique_ptr<IFilter> createSilenceFilter(const FilterDescriptor& descriptor);
    std::unique_ptr<IFilter> createTimestretchFilter(const FilterDescriptor& descriptor);
    std::unique_ptr<IFilter> createLowpassFilter(const FilterDescriptor& descriptor);
    std::unique_ptr<IFilter> createGeneratorFilter(const FilterDescriptor& descriptor); // sin/am/fm по params[0]
} // namespace FilterProducers

} // namespace SoundProcessor

#endif // SOUND_PROCESSOR_INCLUDE_FILTERS_H_
