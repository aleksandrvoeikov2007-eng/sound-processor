#include "waveform.h"

#include <algorithm>
#include <cmath>
#include <stdexcept>

namespace SoundProcessor
{

// заполняет буфер нулями — тишина по умолчанию
Waveform::Waveform(std::size_t sampleCount)
    : _samples(sampleCount, 0)
{
}

// количество отсчётов делим на частоту дискретизации — получаем секунды
double Waveform::durationSec() const
{
    return static_cast<double>(_samples.size()) / SAMPLE_RATE;
}

// секунды умножаем на 1000 — получаем миллисекунды
double Waveform::durationMs() const
{
    return durationSec() * 1000.0;
}

// переводит время в индекс отсчёта; результат не выходит за пределы буфера
std::size_t Waveform::secToSampleIndex(double timeSec) const
{
    if (!std::isfinite(timeSec))
        throw std::invalid_argument("Время должно быть конечным числом.");
    if (timeSec <= 0.0)
        return 0; // отрицательное время — начало сигнала

    if (static_cast<long double>(timeSec) * SAMPLE_RATE >= _samples.size())
        return _samples.size();
    std::size_t index = static_cast<std::size_t>(timeSec * SAMPLE_RATE);
    return std::min(index, _samples.size()); // не выходим за конец буфера
}

// делегирует в secToSampleIndex после перевода единиц
std::size_t Waveform::msToSampleIndex(double timeMs) const
{
    return secToSampleIndex(timeMs / 1000.0);
}

// новые отсчёты при увеличении размера заполняются нулями
void Waveform::resize(std::size_t newSampleCount)
{
    _samples.resize(newSampleCount, 0);
}

// ограничивает значение диапазоном int16_t с математическим округлением
int16_t clampSample(double value)
{
    if (std::isnan(value))
        throw std::invalid_argument("Отсчёт не может быть NaN.");
    if (value > static_cast<double>(SAMPLE_MAX)) return SAMPLE_MAX; // зажимаем сверху
    if (value < static_cast<double>(SAMPLE_MIN)) return SAMPLE_MIN; // зажимаем снизу
    return static_cast<int16_t>(std::lround(value)); // lround — не обрезание дробной части
}

// перегрузка для int32_t — округление не нужно, только проверяем границы
int16_t clampSample(int32_t value)
{
    if (value > SAMPLE_MAX) return SAMPLE_MAX;
    if (value < SAMPLE_MIN) return SAMPLE_MIN;
    return static_cast<int16_t>(value);
}

} // namespace SoundProcessor
