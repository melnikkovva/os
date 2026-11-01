#pragma once
#include <string>
#include <vector>
#include <iostream>
#include <algorithm>
#include <iomanip>

std::string Trim(std::string_view text)
{
    const auto first = text.find_first_not_of(" \t\r\n");
    if (first == std::string_view::npos)
    {
        return {};
    }
    const auto last = text.find_last_not_of(" \t\r\n");
    return std::string(text.substr(first, last - first + 1));
}

std::vector<std::string> FindWords(std::string_view text)
{
    std::vector<std::string> words;
    std::string current;
 
    for (const unsigned char ch : text)
    {
        if (ch >= 'A' && ch <= 'Z')
        {
            current.push_back(static_cast<char>(ch - 'A' + 'a'));
        }
        else if (ch >= 'a' && ch <= 'z')
        {
            current.push_back(static_cast<char>(ch));
        }
        else if (!current.empty())
        {
            words.push_back(std::move(current));
            current.clear();
        }
    }
 
    if (!current.empty())
    {
        words.push_back(std::move(current));
    }
    return words;
}
 
std::vector<std::string> SplitQuery(std::string_view query)
{
    auto words = FindWords(query);
    std::sort(words.begin(), words.end());
    words.erase(std::unique(words.begin(), words.end()), words.end());
    return words;
}
 
