#ifndef SOUND_PROCESSOR_INCLUDE_APPLICATION_H_
#define SOUND_PROCESSOR_INCLUDE_APPLICATION_H_

#include "parser.h"
#include "pipeline.h"
#include "wav_io.h"

namespace SoundProcessor
{

// Связывает все компоненты приложения: парсер, конвертер, WAV-ридер/райтер
// Копирование запрещено — должен существовать в единственном экземпляре
class Application
{
public:
    Application() = default;
    ~Application() = default;

    Application(const Application&) = delete;
    Application& operator=(const Application&) = delete;

public:
    void configure(); // регистрирует все стандартные фильтры; вызывается до start()

    // разбирает argc/argv и запускает обработку
    // возвращает код завершения: 0 — успех, 1 — ошибка
    [[nodiscard]] int start(int argc, char* argv[]);

private:
    // выполняет обработку: строит пайплайн -> читает WAV -> применяет -> записывает
    // каждый этап защищён отдельным try/catch
    [[nodiscard]] int runProcessing(const ArgsParser& parser);

    CmdLineArgs2PipelineConverter _converter; // реестр продюсеров и строитель пайплайна
};

} // namespace SoundProcessor

#endif // SOUND_PROCESSOR_INCLUDE_APPLICATION_H_
