#ifndef SOUND_PROCESSOR_INCLUDE_WAVEFORM_H_
#define SOUND_PROCESSOR_INCLUDE_WAVEFORM_H_

#include <vector>
#include <cstdint>
#include <cstddef>

namespace SoundProcessor
{

// Глобальные константы формата — все WAV-файлы должны им соответствовать
static constexpr uint32_t SAMPLE_RATE = 44100; // частота дискретизации, Гц
static constexpr uint16_t BITS_PER_SAMPLE = 16; // бит на отсчёт
static constexpr uint16_t NUM_CHANNELS = 1; // моно
static constexpr int16_t SAMPLE_MAX = 32767; // верхняя граница int16_t
static constexpr int16_t SAMPLE_MIN = -32768; // нижняя граница int16_t

// Звуковой сигнал в памяти. Передаётся между всеми компонентами приложения:
// WavReader заполняет его, фильтры изменяют, WavWriter сохраняет на диск
class Waveform
{
public:
    Waveform() = default; // пустой сигнал — нормальное начало
    explicit Waveform(std::size_t sampleCount); // выделяет буфер и заполняет нулями

    // правило пяти: копирование и перемещение разрешены, деструктор тривиальный
    Waveform(const Waveform& other) = default;
    Waveform& operator=(const Waveform& other) = default;
    Waveform(Waveform&& other) noexcept = default;
    Waveform& operator=(Waveform&& other) noexcept = default;
    ~Waveform() = default;

public:
    // прямой доступ к буферу отсчётов; две версии — для записи и чтения
    std::vector<int16_t>& samples() { return _samples; }
    const std::vector<int16_t>& samples() const { return _samples; }

    std::size_t sampleCount() const { return _samples.size(); } // число отсчётов
    double durationSec() const; // длительность в секундах
    double durationMs() const; // длительность в миллисекундах

    // перевод времени в индекс отсчёта; результат не выходит за пределы буфера
    std::size_t secToSampleIndex(double timeSec) const;
    std::size_t msToSampleIndex(double timeMs) const;

    bool isEmpty() const { return _samples.empty(); } // проверка на пустоту

    void resize(std::size_t newSampleCount); // новые отсчёты заполняются нулями
    void clear() { _samples.clear(); } // сбрасывает сигнал в пустое состояние

private:
    std::vector<int16_t> _samples; // буфер отсчётов
};

// Ограничивает значение диапазоном int16_t; вызывается после математики над отсчётами
int16_t clampSample(double value);
int16_t clampSample(int32_t value); // перегрузка для целых — без округления

} // namespace SoundProcessor

#endif // SOUND_PROCESSOR_INCLUDE_WAVEFORM_H_
