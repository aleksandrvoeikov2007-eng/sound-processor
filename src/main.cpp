#include "application.h"

#include <iostream>

// вся логика — в Application; здесь только запуск и перехват необработанных исключений
int main(int argc, char* argv[])
{
    SoundProcessor::Application app;
    int exitCode = 0;

    // перехватываем всё что не поймали раньше в Application
    try
    {
        app.configure(); // регистрируем все фильтры
        exitCode = app.start(argc, argv); // разбираем аргументы и запускаем обработку
    }
    catch (const std::exception& exception)
    {
        // std::exception — базовый класс всех стандартных исключений
        std::cerr << "Необработанное исключение: " << exception.what() << "\n";
        return 2;
    }
    catch (...) // ловим всё включая не-std исключения
    {
        std::cerr << "Неизвестное необработанное исключение.\n";
        return 3;
    }

    return exitCode;
}
