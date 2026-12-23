#ifndef SOUND_PROCESSOR_INCLUDE_WAV_IO_H_
#define SOUND_PROCESSOR_INCLUDE_WAV_IO_H_

#include "waveform.h"

#include <fstream>
#include <string>

namespace SoundProcessor
{

// WAV-файл устроен как три последовательных заголовка, после которых идут отсчёты:
// [RiffChunkHeader 12б] [FmtChunkHeader 24б] [DataChunkHeader 8б] [отсчёты...]
//
// __attribute__((packed)) запрещает выравнивание полей структуры компилятором —
// без него sizeof вернёт неверный размер и чтение из файла сломается

struct __attribute__((packed)) RiffChunkHeader
{
    uint32_t chunkId; // сигнатура "RIFF"
    uint32_t chunkDataSize; // размер файла минус 8 байт
    uint32_t waveId; // сигнатура "WAVE"
};

struct __attribute__((packed)) FmtChunkHeader
{
    uint32_t chunkId; // сигнатура "fmt "
    uint32_t chunkDataSize; // размер тела чанка (16 для PCM)
    uint16_t formatTag; // тип кодирования: 1 = PCM
    uint16_t numChannels; // число каналов
    uint32_t samplesPerSec; // частота дискретизации
    uint32_t avgBytesPerSec; // байт в секунду
    uint16_t blockAlign; // байт на один полный отсчёт
    uint16_t bitsPerSample; // бит на отсчёт
};

struct __attribute__((packed)) DataChunkHeader
{
    uint32_t chunkId; // сигнатура "data"
    uint32_t chunkDataSize; // суммарный размер отсчётов в байтах
};

// числовые сигнатуры чанков в little-endian
static constexpr uint32_t RIFF_SIGNATURE = 0x46464952; // "RIFF"
static constexpr uint32_t WAVE_SIGNATURE = 0x45564157; // "WAVE"
static constexpr uint32_t FMT_SIGNATURE = 0x20746D66; // "fmt "
static constexpr uint32_t DATA_SIGNATURE = 0x61746164; // "data"
static constexpr uint16_t PCM_FORMAT_TAG = 1;

// Читает WAV-файл и возвращает Waveform
// Проверяет заголовки; бросает std::runtime_error при несоответствии формату
class WavReader
{
public:
    explicit WavReader(const std::string& filePath);

    [[nodiscard]] Waveform read(); // открывает файл, читает заголовки и отсчёты

private:
    void validateRiffHeader(const RiffChunkHeader& riffHeader) const;
    void validateFmtHeader(const FmtChunkHeader& fmtHeader) const;

    std::string _filePath; // хранится для сообщений об ошибках
};

// Записывает Waveform в WAV-файл
// Заголовки формирует автоматически; бросает std::runtime_error при ошибке записи
class WavWriter
{
public:
    explicit WavWriter(const std::string& filePath);

    void write(const Waveform& waveform);

private:
    std::string _filePath;
};

} // namespace SoundProcessor

#endif // SOUND_PROCESSOR_INCLUDE_WAV_IO_H_
