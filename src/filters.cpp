#include "filters.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>
#include <iostream>
#include <limits>

namespace SoundProcessor
{

static constexpr double PI = 3.14159265358979323846;

// безопасный stod с понятным сообщением об ошибке
static double parseDouble(const std::string& token,
                          const std::string& filterName,
                          const std::string& paramName)
{
    try {
        std::size_t parsed = 0;
        double value = std::stod(token, &parsed);
        if (parsed != token.size() || !std::isfinite(value))
            throw std::invalid_argument("Некорректное число");
        return value;
    }
    catch (const std::exception&)
    {
        throw std::invalid_argument(
            filterName + ": параметр " + paramName +
            " должен быть вещественным числом, получено: " + token);
    }
}

// безопасный stoi с понятным сообщением об ошибке
static int parseInt(const std::string& token,
                    const std::string& filterName,
                    const std::string& paramName)
{
    try {
        std::size_t parsed = 0;
        int value = std::stoi(token, &parsed);
        if (parsed != token.size()) throw std::invalid_argument("Некорректное число");
        return value;
    }
    catch (const std::exception&)
    {
        throw std::invalid_argument(
            filterName + ": параметр " + paramName +
            " должен быть целым числом, получено: " + token);
    }
}

// Проверяем размер до преобразования в целое и выделения памяти.
static std::size_t sampleCountFrom(long double count, bool roundValue = true)
{
    const long double limit = static_cast<long double>(std::vector<int16_t>().max_size());
    if (!std::isfinite(count) || count < 0 || count >= limit)
        throw std::invalid_argument("Размер сигнала выходит за допустимые пределы.");
    long double converted = roundValue ? std::round(count) : std::floor(count);
    if (converted >= limit)
        throw std::invalid_argument("Размер сигнала выходит за допустимые пределы.");
    return static_cast<std::size_t>(converted);
}

AmplFilter::AmplFilter(double amplitudeFactor)
    : _amplitudeFactor(amplitudeFactor)
{
    if (!std::isfinite(amplitudeFactor) || amplitudeFactor < 0.0)
        throw std::invalid_argument("AmplFilter: коэффициент должен быть >= 0.");
}

FilterState AmplFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;

    for (int16_t& sample : waveform->samples())
        sample = clampSample(static_cast<double>(sample) * _amplitudeFactor);

    return FilterState::ok;
}

NormalizeFilter::NormalizeFilter(double targetPeak)
    : _targetPeak(targetPeak)
{
    if (!std::isfinite(targetPeak) || targetPeak < 0.0 || targetPeak > 1.0)
        throw std::invalid_argument("NormalizeFilter: пик должен быть в [0, 1].");
}

FilterState NormalizeFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;
    if (waveform->isEmpty()) return FilterState::emptyInput;

    // ищем максимум по модулю — он станет опорным для масштабирования
    int32_t currentPeak = 0;
    for (int16_t sample : waveform->samples())
    {
        // int32_t перед abs() защищает от UB: |SAMPLE_MIN| переполнил бы int16_t
        int32_t absValue = std::abs(static_cast<int32_t>(sample));
        if (absValue > currentPeak) currentPeak = absValue;
    }

    if (currentPeak == 0) return FilterState::ok; // нулевой сигнал — нечего масштабировать

    double scaleFactor = (_targetPeak * static_cast<double>(SAMPLE_MAX))
                         / static_cast<double>(currentPeak);

    for (int16_t& sample : waveform->samples())
        sample = clampSample(static_cast<double>(sample) * scaleFactor);

    return FilterState::ok;
}

SilenceFilter::SilenceFilter(TimeUnit unit, double startTime, double endTime)
    : _unit(unit), _startTime(startTime), _endTime(endTime)
{
    if (!std::isfinite(startTime) || startTime < 0.0)
        throw std::invalid_argument("SilenceFilter: начало тишины должно быть >= 0.");
    if (!std::isfinite(endTime) || endTime < startTime)
        throw std::invalid_argument("SilenceFilter: конец тишины должен быть >= начала.");
}

FilterState SilenceFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;

    const long double unitsPerSecond = _unit == TimeUnit::seconds ? 1.0L : 1000.0L;
    std::size_t startIndex = sampleCountFrom(
        static_cast<long double>(_startTime) * SAMPLE_RATE / unitsPerSecond, false);
    std::size_t endIndex = sampleCountFrom(
        static_cast<long double>(_endTime) * SAMPLE_RATE / unitsPerSecond, false);

    if (endIndex <= startIndex) return FilterState::ok;

    auto& samples = waveform->samples();

    if (startIndex >= samples.size())
    {
        // точка вставки за концом сигнала — тишина заполняет весь промежуток
        // от текущего конца сигнала до endIndex, включая разрыв до startIndex
        samples.resize(endIndex, 0);
    }
    else
    {
        // вставляем внутрь; хвост сдвигается вправо
        std::size_t silenceSampleCount = endIndex - startIndex;
        samples.insert(
            samples.begin() + static_cast<std::ptrdiff_t>(startIndex),
            silenceSampleCount, 0);
    }

    return FilterState::ok;
}

TimestretchFilter::TimestretchFilter(double stretchFactor)
    : _stretchFactor(stretchFactor)
{
    if (!std::isfinite(stretchFactor) || stretchFactor <= 0.0)
        throw std::invalid_argument("TimestretchFilter: коэффициент должен быть > 0.");
}

FilterState TimestretchFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;
    if (waveform->isEmpty()) return FilterState::emptyInput;

    const auto& originalSamples = waveform->samples();
    std::size_t oldSize = originalSamples.size();
    std::size_t newSize = sampleCountFrom(
        static_cast<long double>(oldSize) * _stretchFactor);

    if (newSize == 0) { waveform->clear(); return FilterState::ok; }

    std::vector<int16_t> stretchedSamples(newSize);

    for (std::size_t newIndex = 0; newIndex < newSize; ++newIndex)
    {
        double sourcePosition = static_cast<double>(newIndex) / _stretchFactor;
        std::size_t leftIndex = static_cast<std::size_t>(sourcePosition);
        double fractionalPart = sourcePosition - static_cast<double>(leftIndex);

        if (leftIndex + 1 < oldSize)
        {
            // линейная интерполяция между соседними отсчётами
            double interpolatedValue =
                static_cast<double>(originalSamples[leftIndex]) * (1.0 - fractionalPart) +
                static_cast<double>(originalSamples[leftIndex + 1]) * fractionalPart;
            stretchedSamples[newIndex] = clampSample(interpolatedValue);
        }
        else
        {
            // крайний отсчёт — правого соседа нет, берём последний доступный
            std::size_t clampedIndex = std::min(leftIndex, oldSize - 1);
            stretchedSamples[newIndex] = originalSamples[clampedIndex];
        }
    }

    waveform->samples() = std::move(stretchedSamples); // move — без лишнего копирования
    return FilterState::ok;
}

LowpassFilter::LowpassFilter(int windowSize)
    : _windowSize(windowSize)
{
    if (windowSize < 1)
        throw std::invalid_argument("LowpassFilter: размер окна должен быть >= 1.");
    if (windowSize % 2 == 0)
        throw std::invalid_argument("LowpassFilter: размер окна должен быть нечётным.");
}

FilterState LowpassFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;
    if (waveform->isEmpty()) return FilterState::emptyInput;

    const auto& originalSamples = waveform->samples();
    std::size_t sampleCount = originalSamples.size();
    const int64_t halfWindow = _windowSize / 2;
    const int64_t lastIndex = static_cast<int64_t>(sampleCount - 1);
    std::vector<int16_t> smoothedSamples(sampleCount);

    // Сумма первого окна с повторением крайних отсчётов.
    int64_t windowSum = halfWindow * originalSamples.front();
    for (int64_t j = 0; j <= std::min(halfWindow, lastIndex); ++j)
        windowSum += originalSamples[static_cast<std::size_t>(j)];
    if (halfWindow > lastIndex)
        windowSum += (halfWindow - lastIndex) * originalSamples.back();

    // При сдвиге окна убираем один отсчёт и добавляем один: O(n).
    for (std::size_t centerIndex = 0; centerIndex < sampleCount; ++centerIndex)
    {
        smoothedSamples[centerIndex] = clampSample(
            static_cast<double>(windowSum) / _windowSize);
        const int64_t center = static_cast<int64_t>(centerIndex);
        const auto left = std::clamp(center - halfWindow, int64_t{0}, lastIndex);
        const auto right = std::clamp(center + halfWindow + 1, int64_t{0}, lastIndex);
        windowSum -= originalSamples[static_cast<std::size_t>(left)];
        windowSum += originalSamples[static_cast<std::size_t>(right)];
    }

    waveform->samples() = std::move(smoothedSamples);
    return FilterState::ok;
}

SinGeneratorFilter::SinGeneratorFilter(double frequencyHz, double durationMs)
    : _frequencyHz(frequencyHz), _durationMs(durationMs)
{
    if (!std::isfinite(frequencyHz) || frequencyHz < 0.0)
        throw std::invalid_argument("SinGeneratorFilter: частота должна быть >= 0.");
    if (!std::isfinite(durationMs) || durationMs < 0.0)
        throw std::invalid_argument("SinGeneratorFilter: длительность должна быть >= 0.");
}

FilterState SinGeneratorFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;

    std::size_t sampleCount = sampleCountFrom(
        static_cast<long double>(_durationMs) / 1000.0L * SAMPLE_RATE);

    waveform->resize(sampleCount); // перезаписываем входной сигнал

    for (std::size_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        double timeSeconds = static_cast<double>(sampleIndex) / SAMPLE_RATE; // t в секундах
        double sampleValue = SAMPLE_MAX * std::sin(2.0 * PI * _frequencyHz * timeSeconds);
        waveform->samples()[sampleIndex] = clampSample(sampleValue);
    }

    return FilterState::ok;
}

AmGeneratorFilter::AmGeneratorFilter(double amplitude, double carrierHz,
                                     double modulationHz, double modulationDepth,
                                     double durationMs)
    : _amplitude(amplitude), _carrierHz(carrierHz),
      _modulationHz(modulationHz), _modulationDepth(modulationDepth),
      _durationMs(durationMs)
{
    if (!std::isfinite(amplitude) || amplitude < 0.0 || amplitude > 1.0)
        throw std::invalid_argument("AmGeneratorFilter: амплитуда должна быть в [0, 1].");
    if (!std::isfinite(carrierHz) || carrierHz < 0.0)
        throw std::invalid_argument("AmGeneratorFilter: частота несущей должна быть >= 0.");
    if (!std::isfinite(modulationHz) || modulationHz < 0.0)
        throw std::invalid_argument("AmGeneratorFilter: частота модуляции должна быть >= 0.");
    if (!std::isfinite(modulationDepth) || modulationDepth < 0.0 || modulationDepth > 1.0)
        throw std::invalid_argument("AmGeneratorFilter: глубина модуляции должна быть в [0, 1].");
    if (!std::isfinite(durationMs) || durationMs < 0.0)
        throw std::invalid_argument("AmGeneratorFilter: длительность должна быть >= 0.");
}

FilterState AmGeneratorFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;

    std::size_t sampleCount = sampleCountFrom(
        static_cast<long double>(_durationMs) / 1000.0L * SAMPLE_RATE);

    waveform->resize(sampleCount);

    for (std::size_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        double timeSeconds = static_cast<double>(sampleIndex) / SAMPLE_RATE;
        double envelope = 1.0 + _modulationDepth * std::sin(2.0 * PI * _modulationHz * timeSeconds); // огибающая
        double carrier = std::sin(2.0 * PI * _carrierHz * timeSeconds); // несущая
        waveform->samples()[sampleIndex] = clampSample(_amplitude * SAMPLE_MAX * envelope * carrier);
    }

    return FilterState::ok;
}

FmGeneratorFilter::FmGeneratorFilter(double amplitude, double carrierHz,
                                     double modulationHz, double deviationHz,
                                     double durationMs)
    : _amplitude(amplitude), _carrierHz(carrierHz),
      _modulationHz(modulationHz), _deviationHz(deviationHz),
      _durationMs(durationMs)
{
    if (!std::isfinite(amplitude) || amplitude < 0.0 || amplitude > 1.0)
        throw std::invalid_argument("FmGeneratorFilter: амплитуда должна быть в [0, 1].");
    if (!std::isfinite(carrierHz) || carrierHz < 0.0)
        throw std::invalid_argument("FmGeneratorFilter: частота несущей должна быть >= 0.");
    if (!std::isfinite(modulationHz) || modulationHz <= 0.0)
        throw std::invalid_argument("FmGeneratorFilter: частота модуляции должна быть > 0."); // делитель в формуле
    if (!std::isfinite(deviationHz) || deviationHz < 0.0)
        throw std::invalid_argument("FmGeneratorFilter: девиация частоты должна быть >= 0.");
    if (!std::isfinite(durationMs) || durationMs < 0.0)
        throw std::invalid_argument("FmGeneratorFilter: длительность должна быть >= 0.");
}

FilterState FmGeneratorFilter::apply(Waveform* waveform)
{
    if (waveform == nullptr) return FilterState::nullInput;

    std::size_t sampleCount = sampleCountFrom(
        static_cast<long double>(_durationMs) / 1000.0L * SAMPLE_RATE);

    waveform->resize(sampleCount);

    for (std::size_t sampleIndex = 0; sampleIndex < sampleCount; ++sampleIndex)
    {
        double timeSeconds = static_cast<double>(sampleIndex) / SAMPLE_RATE;
        // фаза включает отклонение частоты по синусоидальному закону
        double phase = 2.0 * PI * _carrierHz * timeSeconds
                       + (_deviationHz / _modulationHz)
                         * std::sin(2.0 * PI * _modulationHz * timeSeconds);
        waveform->samples()[sampleIndex] = clampSample(_amplitude * SAMPLE_MAX * std::sin(phase));
    }

    return FilterState::ok;
}

namespace FilterProducers
{

std::unique_ptr<IFilter> createAmplFilter(const FilterDescriptor& descriptor)
{
    if (descriptor.params.size() < 1)
        throw std::invalid_argument("ampl: ожидается параметр factor.");
    return std::make_unique<AmplFilter>(parseDouble(descriptor.params[0], "ampl", "factor"));
}

std::unique_ptr<IFilter> createNormalizeFilter(const FilterDescriptor& descriptor)
{
    double targetPeak = 1.0; // необязательный параметр — по умолчанию 1.0
    if (!descriptor.params.empty())
        targetPeak = parseDouble(descriptor.params[0], "normalize", "peak");
    return std::make_unique<NormalizeFilter>(targetPeak);
}

std::unique_ptr<IFilter> createSilenceFilter(const FilterDescriptor& descriptor)
{
    if (descriptor.params.size() < 3)
        throw std::invalid_argument("silence: ожидаются параметры unit start end.");

    const std::string& unitToken = descriptor.params[0];
    SilenceFilter::TimeUnit unit;
    if (unitToken == "sec") unit = SilenceFilter::TimeUnit::seconds;
    else if (unitToken == "ms") unit = SilenceFilter::TimeUnit::milliseconds;
    else throw std::invalid_argument("silence: единица времени должна быть sec или ms.");

    double startTime = parseDouble(descriptor.params[1], "silence", "start");
    double endTime = parseDouble(descriptor.params[2], "silence", "end");
    return std::make_unique<SilenceFilter>(unit, startTime, endTime);
}

std::unique_ptr<IFilter> createTimestretchFilter(const FilterDescriptor& descriptor)
{
    if (descriptor.params.size() < 1)
        throw std::invalid_argument("timestretch: ожидается параметр factor.");
    return std::make_unique<TimestretchFilter>(
        parseDouble(descriptor.params[0], "timestretch", "factor"));
}

std::unique_ptr<IFilter> createLowpassFilter(const FilterDescriptor& descriptor)
{
    if (descriptor.params.size() < 1)
        throw std::invalid_argument("lowpass: ожидается параметр window_size.");
    return std::make_unique<LowpassFilter>(
        parseInt(descriptor.params[0], "lowpass", "window_size"));
}

// params[0] определяет тип генератора: sin, am или fm
std::unique_ptr<IFilter> createGeneratorFilter(const FilterDescriptor& descriptor)
{
    if (descriptor.params.empty())
        throw std::invalid_argument("generator: ожидается тип сигнала (sin, am, fm).");

    const std::string& signalType = descriptor.params[0];

    if (signalType == "sin")
    {
        if (descriptor.params.size() < 3)
            throw std::invalid_argument("generator sin: ожидаются frequency_hz и duration_ms.");
        return std::make_unique<SinGeneratorFilter>(
            parseDouble(descriptor.params[1], "generator sin", "frequency_hz"),
            parseDouble(descriptor.params[2], "generator sin", "duration_ms"));
    }
    else if (signalType == "am")
    {
        if (descriptor.params.size() < 6)
            throw std::invalid_argument(
                "generator am: ожидаются amplitude carrier_hz mod_hz depth duration_ms.");
        return std::make_unique<AmGeneratorFilter>(
            parseDouble(descriptor.params[1], "generator am", "amplitude"),
            parseDouble(descriptor.params[2], "generator am", "carrier_hz"),
            parseDouble(descriptor.params[3], "generator am", "modulation_hz"),
            parseDouble(descriptor.params[4], "generator am", "depth"),
            parseDouble(descriptor.params[5], "generator am", "duration_ms"));
    }
    else if (signalType == "fm")
    {
        if (descriptor.params.size() < 6)
            throw std::invalid_argument(
                "generator fm: ожидаются amplitude carrier_hz mod_hz deviation_hz duration_ms.");
        return std::make_unique<FmGeneratorFilter>(
            parseDouble(descriptor.params[1], "generator fm", "amplitude"),
            parseDouble(descriptor.params[2], "generator fm", "carrier_hz"),
            parseDouble(descriptor.params[3], "generator fm", "modulation_hz"),
            parseDouble(descriptor.params[4], "generator fm", "deviation_hz"),
            parseDouble(descriptor.params[5], "generator fm", "duration_ms"));
    }
    else
    {
        throw std::invalid_argument(
            "generator: неизвестный тип " + signalType + ". Ожидается sin, am или fm.");
    }
}

} // namespace FilterProducers

} // namespace SoundProcessor
