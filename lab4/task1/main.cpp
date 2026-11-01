// Запуск:
//   ./search_engine
//
// Команды:
//   add_file PATH       Добавить текстовый файл или обновить ранее добавленный.
//   find WORDS...       Найти документы хотя бы с одним словом запроса.
//   help                Показать список команд.
//   exit                Завершить программу.
//
// TODO для лабораторной работы (пока НЕ реализовано):
//   * Сделать DocumentDb потокобезопасным; поддержать одновременное чтение и запись.
//   * Добавить команды индексирования каталогов и удаления документов.
//   * Разбивать текст на отдельные слова вместо поиска подстрок.
//   * Индексировать файлы в фоне с использованием ограниченного пула потоков.
//   * Необязательно: инвертированный индекс и ранжирование по TF-IDF.

#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <fstream>
#include <iomanip>
#include <limits>
#include <sstream>
#include <stdexcept>
#include <string>
#include <string_view>
#include <utility>
#include "DocumentDb.h"
#include "UserInterface.h"

int main()
{
    DocumentDb documents;
    UserInterface ui(documents);
    ui.RunCommands();
}