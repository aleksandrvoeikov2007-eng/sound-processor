#include "wav_io.h"

#include <stdexcept>
#include <limits>

namespace SoundProcessor
{

// запоминаем путь для сообщений об ошибках
WavReader::WavReader(const std::string& filePath)
    : _filePath(filePath)
{
}

// проверяем сигнатуры RIFF и WAVE — без них файл читать бессмысленно
void WavReader::validateRiffHeader(const RiffChunkHeader& riffHeader) const
{
    if (riffHeader.chunkId != RIFF_SIGNATURE)
        throw std::runtime_error("WAV reader: файл " + _filePath + " не является RIFF-контейнером.");
    if (riffHeader.waveId != WAVE_SIGNATURE)
        throw std::runtime_error("WAV reader: файл " + _filePath + " не является WAVE-файлом.");
}

// проверяем формат: только PCM, моно, 44100 Гц, 16 бит
void WavReader::validateFmtHeader(const FmtChunkHeader& fmtHeader) const
{
    if (fmtHeader.chunkId != FMT_SIGNATURE)
        throw std::runtime_error("WAV reader: ожидался чанк fmt.");
    if (fmtHeader.chunkDataSize < 16)
        throw std::runtime_error("WAV reader: слишком короткий fmt-чанк.");
    if (fmtHeader.blockAlign != NUM_CHANNELS * BITS_PER_SAMPLE / 8 ||
        fmtHeader.avgBytesPerSec != SAMPLE_RATE * NUM_CHANNELS * BITS_PER_SAMPLE / 8)
        throw std::runtime_error("WAV reader: некорректные параметры выравнивания PCM.");
    if (fmtHeader.formatTag != PCM_FORMAT_TAG)
        throw std::runtime_error("WAV reader: поддерживается только PCM-формат.");
    if (fmtHeader.numChannels != NUM_CHANNELS)
        throw std::runtime_error("WAV reader: поддерживается только моно (1 канал).");
    if (fmtHeader.samplesPerSec != SAMPLE_RATE)
        throw std::runtime_error("WAV reader: поддерживается только частота 44100 Гц.");
    if (fmtHeader.bitsPerSample != BITS_PER_SAMPLE)
        throw std::runtime_error("WAV reader: поддерживается только 16 бит на отсчёт.");
}

// открывает файл, читает три заголовка и все отсчёты; возвращает готовый Waveform
Waveform WavReader::read()
{
    // бинарный режим обязателен — текстовый режим испортит данные
    std::ifstream fileStream(_filePath, std::ios::binary);
    if (!fileStream.is_open())
        throw std::runtime_error("WAV reader: не удалось открыть файл " + _filePath);

    fileStream.seekg(0, std::ios::end);
    const std::streamoff actualSize = fileStream.tellg();
    fileStream.seekg(0);
    if (actualSize < 44)
        throw std::runtime_error("WAV reader: файл слишком короткий.");

    // читаем заголовки блоками — reinterpret_cast даёт побайтовый доступ к структурам
    RiffChunkHeader riffHeader{};
    fileStream.read(reinterpret_cast<char*>(&riffHeader), sizeof(riffHeader));
    if (!fileStream)
        throw std::runtime_error("WAV reader: ошибка чтения RIFF-заголовка.");
    validateRiffHeader(riffHeader);
    const uint64_t riffEnd = uint64_t{riffHeader.chunkDataSize} + 8;
    if (riffEnd < 44 || riffEnd > static_cast<uint64_t>(actualSize))
        throw std::runtime_error("WAV reader: неверный размер RIFF или обрезанный файл.");

    FmtChunkHeader fmtHeader{};
    fileStream.read(reinterpret_cast<char*>(&fmtHeader), sizeof(fmtHeader));
    if (!fileStream)
        throw std::runtime_error("WAV reader: ошибка чтения fmt-чанка.");
    validateFmtHeader(fmtHeader);

    // некоторые программы пишут расширенный fmt-чанк — пропускаем лишние байты
    const uint64_t fmtEnd = 20 + uint64_t{fmtHeader.chunkDataSize}
                            + (fmtHeader.chunkDataSize % 2);
    if (fmtEnd + sizeof(DataChunkHeader) > riffEnd)
        throw std::runtime_error("WAV reader: fmt-чанк выходит за границы файла.");
    fileStream.seekg(static_cast<std::streamoff>(fmtEnd), std::ios::beg);

    DataChunkHeader dataHeader{};
    fileStream.read(reinterpret_cast<char*>(&dataHeader), sizeof(dataHeader));
    if (!fileStream)
        throw std::runtime_error("WAV reader: ошибка чтения data-чанка.");
    if (dataHeader.chunkId != DATA_SIGNATURE)
        throw std::runtime_error("WAV reader: ожидался чанк data.");

    const uint64_t dataStart = fmtEnd + sizeof(DataChunkHeader);
    if (dataHeader.chunkDataSize % 2 != 0 ||
        dataStart + dataHeader.chunkDataSize > riffEnd)
        throw std::runtime_error("WAV reader: неверный размер аудиоданных.");

    // вычисляем число отсчётов из размера данных в байтах
    std::size_t bytesPerSample = BITS_PER_SAMPLE / 8;
    std::size_t sampleCount = dataHeader.chunkDataSize / bytesPerSample;

    // читаем все отсчёты одним блоком — минимизируем число IO-операций
    Waveform waveform(sampleCount);
    fileStream.read(
        reinterpret_cast<char*>(waveform.samples().data()),
        static_cast<std::streamsize>(sampleCount * bytesPerSample)
    );

    if (!fileStream)
        throw std::runtime_error("WAV reader: ошибка чтения аудиоданных.");

    return waveform;
}

// запоминаем путь для сообщений об ошибках
WavWriter::WavWriter(const std::string& filePath)
    : _filePath(filePath)
{
}

// формирует три заголовка и записывает их вместе с отсчётами
void WavWriter::write(const Waveform& waveform)
{
    // ios::trunc — перезаписываем файл если он уже существует
    std::ofstream fileStream(_filePath, std::ios::binary | std::ios::trunc);
    if (!fileStream.is_open())
        throw std::runtime_error("WAV writer: не удалось открыть файл для записи " + _filePath);

    // заранее считаем размер аудиоданных — он нужен в нескольких заголовках
    std::size_t sampleCount = waveform.sampleCount();
    std::size_t bytesPerSample = BITS_PER_SAMPLE / 8;
    uint32_t audioDataBytes = static_cast<uint32_t>(sampleCount * bytesPerSample);

    if (sampleCount > (std::numeric_limits<uint32_t>::max() - uint64_t{36}) / bytesPerSample)
        throw std::runtime_error("WAV writer: сигнал превышает предел размера RIFF.");

    // формируем и записываем RIFF-заголовок
    RiffChunkHeader riffHeader{};
    riffHeader.chunkId = RIFF_SIGNATURE;
    riffHeader.chunkDataSize = 36 + audioDataBytes; // 36 = суммарный размер fmt и data заголовков
    riffHeader.waveId = WAVE_SIGNATURE;
    fileStream.write(reinterpret_cast<const char*>(&riffHeader), sizeof(riffHeader));

    // формируем и записываем fmt-чанк
    FmtChunkHeader fmtHeader{};
    fmtHeader.chunkId = FMT_SIGNATURE;
    fmtHeader.chunkDataSize = 16;
    fmtHeader.formatTag = PCM_FORMAT_TAG;
    fmtHeader.numChannels = NUM_CHANNELS;
    fmtHeader.samplesPerSec = SAMPLE_RATE;
    fmtHeader.bitsPerSample = BITS_PER_SAMPLE;
    fmtHeader.blockAlign = static_cast<uint16_t>(NUM_CHANNELS * bytesPerSample);
    fmtHeader.avgBytesPerSec = SAMPLE_RATE * fmtHeader.blockAlign;
    fileStream.write(reinterpret_cast<const char*>(&fmtHeader), sizeof(fmtHeader));

    // формируем и записываем data-заголовок
    DataChunkHeader dataHeader{};
    dataHeader.chunkId = DATA_SIGNATURE;
    dataHeader.chunkDataSize = audioDataBytes;
    fileStream.write(reinterpret_cast<const char*>(&dataHeader), sizeof(dataHeader));

    // записываем отсчёты одним блоком
    if (sampleCount > 0)
    {
        fileStream.write(
            reinterpret_cast<const char*>(waveform.samples().data()),
            static_cast<std::streamsize>(audioDataBytes)
        );
    }

    if (!fileStream)
        throw std::runtime_error("WAV writer: ошибка записи в файл " + _filePath);
}

} // namespace SoundProcessor
