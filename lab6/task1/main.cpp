#include "./Editor/Editor.h"
#include <filesystem>
#include <iostream>
#include <stdexcept>
#include <string>

int main()
{
    try
    {
        std::string filename;
        uint32_t width = 0, height = 0, levels = 0;

        std::cout << "File name: ";
        std::cin >> filename;

        if (!std::filesystem::exists(filename))
        {
            std::cout << "Width: ";
            std::cin >> width;
            std::cout << "Height: ";
            std::cin >> height;
            std::cout << "Mip levels: ";
            std::cin >> levels;
        }

        GigapixelEditor editor;
        if (!editor.Init(filename, width, height, levels))
        {
            throw std::runtime_error("Failed initialized editor");
        }
        editor.Run();
    }
    catch (const std::exception& e)
    {
        std::cerr << "Error: " << e.what() << "\n";
        return 1;
    }
}