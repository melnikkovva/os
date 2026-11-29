#pragma once
#include <algorithm>
#include <cmath>
#include <filesystem>
#include <fstream>
#include <mutex>
#include <shared_mutex>
#include <stdexcept>
#include <string>
#include <string_view>
#include <unordered_map>
#include <vector>
#include "Utils.h"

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
    static fs::path NormalizeDir(const fs::path& path)
    {
        fs::path dir = fs::absolute(path).lexically_normal();
        if (!dir.has_filename())
        {
            dir = dir.parent_path();
        }
        return dir;
    }

    fs::path AddDocument(const fs::path& path)
    {
        const fs::path filePath = NormalizeDir(path);
        std::error_code ec;
        if (!fs::exists(filePath, ec))
        {
            throw std::runtime_error("path not found: " + filePath.string());
        }
        if (!fs::is_regular_file(filePath, ec))
        {
            throw std::runtime_error("not a regular file: " + filePath.string());
        }
        Document doc = ReadDocument(filePath);

        std::unique_lock lock(m_mutex);
        auto [it, isNew] = m_idByPath.try_emplace(filePath, m_nextId);
        if (isNew)
        {
            ++m_nextId;
        }
        else
        {
            EraseFromIndex(it->second);
        }

        const DocumentId id = it->second;
        for (const auto& [word, count] : doc.wordCounts)
        {
            m_index[word][id] = count;
        }
        m_documents[id] = std::move(doc);
        return filePath;
    }

    bool RemoveDocument(const fs::path& path)
    {
        const fs::path filePath = NormalizeDir(path);
        std::unique_lock lock(m_mutex);
        const auto it = m_idByPath.find(filePath);
        if (it == m_idByPath.end())
        {
            return false;
        }
        EraseFromIndex(it->second);
        m_idByPath.erase(it);
        return true;
    }

    std::size_t RemoveDirectory(const fs::path& path, bool recursive = false)
    {
        const fs::path dir = NormalizeDir(path);
        std::unique_lock lock(m_mutex);
        std::size_t removed = 0;
        for (auto it = m_idByPath.begin(); it != m_idByPath.end();)
        {
            if (IsInDirectory(it->first, dir, recursive))
            {
                EraseFromIndex(it->second);
                it = m_idByPath.erase(it);
                ++removed;
            }
            else
            {
                ++it;
            }
        }
        return removed;
    }

    SearchResults FindDocuments(std::string_view query, std::size_t start = 0,
                                std::size_t count = SIZE_MAX) const
    {
        const std::vector<std::string> words = SplitQuery(query); 
        SearchResults results;
        if (words.empty())
        {
            return results;
        }

        {
            std::shared_lock lock(m_mutex);
            const std::size_t totalDocs = m_documents.size();

            std::unordered_map<DocumentId, double> scores;
            for (const std::string& word : words)
            {
                const auto indexIt = m_index.find(word);
                if (indexIt == m_index.end())
                {
                    continue; 
                }

                const auto& postings = indexIt->second; 
                const double idf = std::log(static_cast<double>(totalDocs) / postings.size());
                for (const auto& [id, wordCount] : postings)
                {
                    scores[id] += static_cast<double>(wordCount) / m_documents.at(id).totalWords * idf;
                }
            }

            for (const auto& [id, score] : scores)
            {
                if (score > 0.0)
                {
                    results.push_back({ id, m_documents.at(id).path, score }); 
                }
            }
        }

        std::sort(results.begin(), results.end(), [](const auto& a, const auto& b)
        {
            return a.relevance != b.relevance ? a.relevance > b.relevance : a.docId < b.docId;
        });

        if (start >= results.size())
        {
            return {};
        }
        const std::size_t end = start + std::min(count, results.size() - start);
        return SearchResults(results.begin() + start, results.begin() + end);
    }

private:
    struct Document
    {
        fs::path path;
        std::size_t totalWords = 0;             
        std::unordered_map<std::string, std::size_t> wordCounts; 
    };

    static Document ReadDocument(const fs::path& path)
    {
        std::ifstream input(path);
        if (!input)
        {
            throw std::runtime_error("cannot open file: " + path.string());
        }
        Document doc;
        doc.path = path;
        for (std::string line; std::getline(input, line);)
        {
            for (std::string& word : FindWords(line))
            {
                ++doc.wordCounts[std::move(word)];
                ++doc.totalWords;
            }
        }
        if (!input.eof())
        {
            throw std::runtime_error("cannot read file: " + path.string());
        }
        return doc;
    }

    static bool IsInDirectory(const fs::path& file, const fs::path& dir, bool recursive)
    {
        fs::path parent = file.parent_path();
        if (!recursive)
        {
            return parent == dir;
        }
        while (parent != dir)
        {
            const fs::path next = parent.parent_path();
            if (next == parent)
            {
                return false; 
            }
            parent = next;
        }
        return true;
    }

    void EraseFromIndex(DocumentId id)
    {
        const auto docIt = m_documents.find(id);
        if (docIt == m_documents.end()) return;
        for (const auto& [word, count] : docIt->second.wordCounts)
        {
            const auto indexIt = m_index.find(word);
            indexIt->second.erase(id);
            if (indexIt->second.empty())
            {
                m_index.erase(indexIt);
            }
        }
        m_documents.erase(docIt);
    }

    std::unordered_map<fs::path, DocumentId> m_idByPath;
    std::unordered_map<DocumentId, Document> m_documents;
    std::unordered_map<std::string, std::unordered_map<DocumentId, std::size_t>> m_index;
    DocumentId m_nextId = 1;
    mutable std::shared_mutex m_mutex;
};