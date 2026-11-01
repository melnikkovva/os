#pragma once
#include <stdexcept>
#include <cstddef>
#include <cstdint>
#include <unordered_map>
#include <filesystem>
#include <fstream>
#include <mutex>
#include "Utils.h"
#include <shared_mutex>
#include <string>
#include <unordered_set>
#include <vector>
#include <limits>

using DocumentId = std::uint64_t;

namespace fs = std::filesystem;

struct SearchResultItem
{
    DocumentId docId;
    fs::path docPath;
    double relevance;
};

using SearchResults = std::vector<SearchResultItem>;

class DocumentDb
{
public:
    fs::path AddDocument(const fs::path& path)
    {
        const fs::path normalizedPath = fs::absolute(path).lexically_normal();

        std::error_code ec;
        if (!fs::exists(normalizedPath, ec))
        {
            throw std::runtime_error("path not found: " + normalizedPath.string());
        }
        if (!fs::is_regular_file(normalizedPath, ec))
        {
            throw std::runtime_error("not a regular file: " + normalizedPath.string());
        }

        std::unordered_set<std::string> words = ReadWords(normalizedPath);

        std::lock_guard lock(m_mutex);
        auto [it, inserted] = m_documents.try_emplace(normalizedPath);
        if (inserted)
        {
            it->second.id = m_nextDocumentId++;
        }
        it->second.words = std::move(words);
        return normalizedPath;
    }

    bool RemoveDocument(const fs::path& path)
    {
        const fs::path normalizedPath = fs::absolute(path).lexically_normal();
        std::lock_guard lock(m_mutex);
        return m_documents.erase(normalizedPath) > 0;
    }
    
    std::size_t RemoveDirectory(const fs::path& path)
    {
        const fs::path directory = fs::absolute(path).lexically_normal();
        std::lock_guard lock(m_mutex);
        return std::erase_if(m_documents, [&](const auto& entry)
        {
            return entry.first.parent_path() == directory;
        });
    }

    SearchResults FindDocuments(
        std::string_view queryString,
        std::size_t start = 0,
        std::size_t count = std::numeric_limits<std::size_t>::max())
    {
        const auto words = SplitQuery(queryString);
        SearchResults results;
        if (words.empty())
        {
            return results;
        }

        {
            std::shared_lock lock(m_mutex);
            for (const auto& [path, doc] : m_documents)
            {
                std::size_t matched = 0;
                for (const std::string& word : words)
                {
                    matched += doc.words.count(word);
                }
                if (matched > 0)
                {
                    results.push_back({ doc.id, path, static_cast<double>(matched) });
                }
            }
        }

        std::sort(results.begin(), results.end(),
            [](const SearchResultItem& a, const SearchResultItem& b)
            {
                if (a.relevance != b.relevance)
                {
                    return a.relevance > b.relevance;
                }
                return a.docId < b.docId;
            });

        if (start >= results.size())
        {
            return {};
        }
        const std::size_t take = std::min(count, results.size() - start);
        return SearchResults(
            results.begin() + static_cast<std::ptrdiff_t>(start),
            results.begin() + static_cast<std::ptrdiff_t>(start + take));
    }

private:
    struct Document
    {
        DocumentId id = 0;
        std::unordered_set<std::string> words; 
    };

    static std::unordered_set<std::string> ReadWords(const fs::path& path)
    {
        std::ifstream input(path);
        if (!input)
        {
            throw std::runtime_error("cannot open file: " + path.string());
        }

        std::unordered_set<std::string> words;
        for (std::string line; std::getline(input, line);)
        {
            for (auto& word : FindWords(line))
            {
                words.insert(std::move(word));
            }
        }
        if (!input.eof())
        {
            throw std::runtime_error("cannot read file: " + path.string());
        }
        return words;
    }

    std::unordered_map<fs::path, Document> m_documents;
    DocumentId m_nextDocumentId = 1;
    std::shared_mutex m_mutex;
};