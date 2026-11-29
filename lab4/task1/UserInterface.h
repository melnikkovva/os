#pragma once
#include <vector>
#include <thread>
#include <fstream>
#include <sstream>
#include <iomanip>
#include <iostream>
#include "DocumentDb.h"
#include <mutex>
#include <chrono>
#include <future>
#include <condition_variable>
#include <memory>
#include <boost/asio/post.hpp>
#include <boost/asio/thread_pool.hpp>

const size_t NUM_POOL = 4;

class UserInterface
{
public:
    explicit UserInterface(DocumentDb& documents)
        : m_documents(documents)
    {
    }

    void RunCommands()
    {
        PrintHelp();
        for (std::string line; std::getline(std::cin, line);)
        {
            std::istringstream input(line);
            std::string command;
            input >> command;
            if (command.empty())
            {
                continue;
            }

            std::string args;
            std::getline(input, args);
            args = Trim(args);

            try
            {
                if (command == "add_file")
                {
                    AddFile(args);
                }
                else if (command == "find")
                {
                    Find(args);
                }
                else if (command == "help")
                {
                    PrintHelp();
                }
                else if (command == "exit" || command == "quit")
                {
                    return;
                }
                else if (command == "add_dir")
                {
                    AddDirectory(args);
                }
                else if (command == "wait")
                {
                    WaitForIndexing();
                    std::cout << "Indexing completed\n";
                }
                else if (command == "remove_file")
                {
                    RemoveFile(args);
                }
                else if (command == "remove_dir")
                {
                    RemoveDirectory(args);
                }
                else if (command == "find_batch")
                {
                    FindBatch(args);
                }
                else if (command == "add_dir_recursive")
                {
                    AddDirectoryRecursive(args);
                }
                else if (command == "remove_dir_recursive")
                {
                    RemoveDirectoryRecursive(args);
                }
                else
                {
                    std::cout << "error: unknown command: " << command << '\n';
                }
            }
            catch (const std::exception& e)
            {
                std::cout << "error: " << e.what() << '\n';
            }
        }
    }

    ~UserInterface()
    {
        WaitForIndexing();
        m_pool.join();
    }

private:
    void AddFile(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected add_file PATH\n";
            return;
        }
        const fs::path indexed = m_documents.AddDocument(path);
        std::cout << "Document indexed: " << indexed.string() << '\n';
    }

    void Find(const std::string& query)
    {
        std::cout << FormatSearchResult(query, 0, false);
    }

    void AddDirectory(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected add_dir PATH\n";
            return;
        }

        fs::path directory = fs::absolute(path).lexically_normal();
        if (!directory.has_filename())
        {
            directory = directory.parent_path();
        }

        if (!fs::exists(directory))
        {
            std::cout << "error: path not found: " << directory.string() << '\n';
            return;
        }
        if (!fs::is_directory(directory))
        {
            std::cout << "error: not a directory: " << directory.string() << '\n';
            return;
        }

        for (const auto& entry : fs::directory_iterator(directory))
        {
            if (!entry.is_regular_file())
            {
                continue;
            }

            SubmitIndexingTask(entry.path());
        }

        std::cout << "Indexing started\n";
    }

    void AddDirectoryRecursive(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected add_dir PATH\n";
            return;
        }

        fs::path directory = fs::absolute(path).lexically_normal();
        if (!directory.has_filename())
        {
            directory = directory.parent_path();
        }

        if (!fs::exists(directory))
        {
            std::cout << "error: path not found: " << directory.string() << '\n';
            return;
        }
        if (!fs::is_directory(directory))
        {
            std::cout << "error: not a directory: " << directory.string() << '\n';
            return;
        }

        for (const auto& entry : fs::recursive_directory_iterator(directory))
        {
            if (!entry.is_regular_file())
            {
                continue;
            }

            SubmitIndexingTask(entry.path());
        }

        std::cout << "Indexing started\n";
    }

    void WaitForIndexing()
    {
        std::unique_lock<std::mutex> lock(m_taskMutex);

        m_tasksCv.wait(lock, [this]()
        {
            return m_pendingTask == 0;
        });
    }

    void SubmitIndexingTask(const std::filesystem::path& path)
    {
        {
            std::lock_guard<std::mutex> lock(m_taskMutex);
            ++m_pendingTask;
        }

        try
        {
            boost::asio::post(m_pool, [this, path]()
            {
                try
                {
                    m_documents.AddDocument(path);
                }
                catch (const std::exception& e)
                {
                    std::cerr << "error: " << e.what() << '\n';
                }
                catch (...)
                {
                    std::cerr << "error: unknown error while indexing " << path << std::endl;
                }

                {
                    std::lock_guard<std::mutex> lock(m_taskMutex);
                    --m_pendingTask;
                }

                m_tasksCv.notify_all();
            });
        }
        catch (...)
        {
            {
                std::lock_guard<std::mutex> lock(m_taskMutex);
                --m_pendingTask;
            }

            m_tasksCv.notify_all();
            throw;
        }
    }

    void RemoveFile(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected remove_file PATH\n";
            return;
        }
        if (m_documents.RemoveDocument(path))
        {
            std::cout << "File removed from index\n";
        }
        else
        {
            std::cout << "File not found in index\n";
        }
    }

    void RemoveDirectory(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected remove_dir PATH\n";
            return;
        }
        m_documents.RemoveDirectory(path);
        std::cout << "Directory removed from index\n";
    }

    void RemoveDirectoryRecursive(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected remove_dir PATH\n";
            return;
        }
        for (const auto& entry : fs::recursive_directory_iterator(path))
        {
            if (!entry.is_regular_file())
            {
                continue;
            }

            m_documents.RemoveDirectory(path);
        }
        std::cout << "Directory removed from index\n";
    }

    std::string FormatSearchResult(const std::string& query, std::size_t index, bool numbered)
    {
        if (SplitQuery(query).empty())
        {
            return "error: empty query\n";
        }

        const auto start = std::chrono::steady_clock::now();
        const auto results = m_documents.FindDocuments(query, 0, 10);
        const auto end = std::chrono::steady_clock::now();
        const std::chrono::duration<double> elapsed = end - start;

        std::ostringstream out;
        if (numbered)
        {
            out << (index + 1) << ". query: " << query << '\n';
            out << std::fixed << std::setprecision(4);
            out << "   Search took " << elapsed.count() << "s:\n";
            if (results.empty())
            {
                out << "   No documents found.\n";
            }
            else
            {
                for (std::size_t r = 0; r < results.size(); ++r)
                {
                    const auto& item = results[r];
                    out << "   " << (r + 1)
                        << ". id:" << item.docId
                        << ", relevance:" << std::setprecision(2)
                        << item.relevance
                        << ", path:" << item.docPath.string() << '\n';
                }
            }
            out << "---\n";
        }
        else
        {
            out << std::fixed << std::setprecision(4);
            out << "Search took " << elapsed.count() << "s:\n";
            if (results.empty())
            {
                out << "No documents found.\n";
            }
            else
            {
                for (std::size_t r = 0; r < results.size(); ++r)
                {
                    const auto& item = results[r];
                    out << (r + 1)
                        << ". id:" << item.docId
                        << ", relevance:" << std::setprecision(2)
                        << item.relevance
                        << ", path:" << item.docPath.string() << '\n';
                }
            }
        }
        return out.str();
    }

    void FindBatch(const std::string& path)
    {
        if (path.empty())
        {
            std::cout << "error: expected find_batch PATH\n";
            return;
        }

        std::ifstream input(path);
        if (!input)
        {
            std::cout << "error: cannot open file: " << path << '\n';
            return;
        }

        std::vector<std::string> queries;
        for (std::string line; std::getline(input, line);)
        {
            line = Trim(line);
            if (!line.empty())
            {
                queries.push_back(std::move(line));
            }
        }

        if (queries.empty())
        {
            std::cout << "error: no queries in file: " << path << '\n';
            return;
        }

        for (std::size_t i = 0; i < queries.size(); ++i)
        {
            {
                std::lock_guard<std::mutex> lock(m_taskMutex);
                ++m_pendingTask;
            }

            std::string q = queries[i];
            
            boost::asio::post(m_pool, [this, i, q = std::move(q)]()
            {
                std::string result_str;
                try
                {
                    result_str = FormatSearchResult(q, i, true);
                }
                catch (const std::exception& e)
                {
                    result_str = "error: query \"" + q + "\": " + e.what() + "\n---\n";
                }
                catch (...)
                {
                    result_str = "error: unknown error for query \"" + q + "\"\n---\n";
                }

                {
                    std::lock_guard<std::mutex> lock(m_taskMutex);
                    std::cout << result_str;
                    
                    --m_pendingTask;
                }

                m_tasksCv.notify_all();
            });
        }

        WaitForIndexing(); 
    }


    static void PrintHelp()
    {
        std::cout << "Commands:\n"
                  << "  add_file PATH    - add/update a text file\n"
                  << "  add_dir PATH     - index files of a directory in background\n"
                  << "  find WORDS...    - search (up to 10 results)\n"
                  << "  find_batch PATH  - run queries from a file in parallel\n"
                  << "  remove_file PATH - remove a file from the index\n"
                  << "  remove_dir PATH  - remove directory files from the index\n"
                  << "  wait             - wait for background indexing\n"
                  << "  help             - show these commands\n"
                  << "  exit             - quit\n";
    }

    DocumentDb& m_documents;
    std::size_t m_pendingTask = 0;
    std::mutex m_taskMutex;
    std::condition_variable m_tasksCv;
    boost::asio::thread_pool m_pool{ NUM_POOL };
};