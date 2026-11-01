#include <catch2/catch_test_macros.hpp>
#include "DocumentDb.h"
#include "UserInterface.h"
#include <atomic>
#include <sstream>
#include <thread>
#include <vector>

const fs::path TEST_DIR = fs::temp_directory_path() / "docsearch_tests";

void PrepareDir()
{
    fs::remove_all(TEST_DIR);
    fs::create_directories(TEST_DIR);
}

fs::path WriteFile(const std::string& name, const std::string& text)
{
    fs::path path = TEST_DIR / name;
    std::ofstream file(path);
    file << text;
    return path;
}

std::string RunCommands(const std::string& commands)
{
    std::istringstream in(commands);
    std::ostringstream out;
    std::streambuf* oldIn = std::cin.rdbuf(in.rdbuf());
    std::streambuf* oldOut = std::cout.rdbuf(out.rdbuf());
    {
        DocumentDb db;
        UserInterface ui(db);
        ui.RunCommands();
    }
    std::cin.rdbuf(oldIn);
    std::cout.rdbuf(oldOut);
    return out.str();
}

TEST_CASE("add one file")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "linux kernel"));

    CHECK(db.FindDocuments("linux").size() == 1);
}

TEST_CASE("add several files")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "hello"));
    db.AddDocument(WriteFile("b.txt", "hello"));
    db.AddDocument(WriteFile("c.txt", "hello"));

    CHECK(db.FindDocuments("hello").size() == 3);
}

TEST_CASE("add same file twice")
{
    PrepareDir();
    DocumentDb db;
    fs::path file = WriteFile("a.txt", "hello");
    db.AddDocument(file);
    db.AddDocument(file);

    CHECK(db.FindDocuments("hello").size() == 1);
}

TEST_CASE("update keeps id")
{
    PrepareDir();
    DocumentDb db;
    fs::path file = WriteFile("a.txt", "old");
    db.AddDocument(file);
    DocumentId oldId = db.FindDocuments("old")[0].docId;

    WriteFile("a.txt", "new");
    db.AddDocument(file);

    CHECK(db.FindDocuments("old").empty());
    REQUIRE(db.FindDocuments("new").size() == 1);
    CHECK(db.FindDocuments("new")[0].docId == oldId);
}

TEST_CASE("find one word")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "linux kernel"));
    db.AddDocument(WriteFile("b.txt", "windows"));

    SearchResults results = db.FindDocuments("windows");
    REQUIRE(results.size() == 1);
    CHECK(results[0].docPath.filename() == "b.txt");
}

TEST_CASE("find several words")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "linux kernel"));

    SearchResults results = db.FindDocuments("linux kernel mode");
    REQUIRE(results.size() == 1);
    CHECK(results[0].relevance == 2.0);
}

TEST_CASE("find ignores case")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "Linux"));

    CHECK(db.FindDocuments("LINUX").size() == 1);
}

TEST_CASE("find with punctuation")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "Hello, world! Linux-based OS version 2.0"));

    CHECK(db.FindDocuments("hello").size() == 1);
    CHECK(db.FindDocuments("world").size() == 1);
    CHECK(db.FindDocuments("based").size() == 1);
    CHECK(db.FindDocuments("os").size() == 1);
}

TEST_CASE("find does not match part of a word")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "start"));

    CHECK(db.FindDocuments("art").empty());
}

TEST_CASE("find sorts results")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("1.txt", "mode"));           
    db.AddDocument(WriteFile("2.txt", "linux kernel"));      
    db.AddDocument(WriteFile("3.txt", "linux kernel mode")); 
    db.AddDocument(WriteFile("4.txt", "kernel linux"));      

    SearchResults results = db.FindDocuments("linux kernel mode");
    REQUIRE(results.size() == 4);
    CHECK(results[0].docId == 3);
    CHECK(results[1].docId == 2);
    CHECK(results[2].docId == 4);
    CHECK(results[3].docId == 1);
}

TEST_CASE("find with empty query returns nothing")
{
    DocumentDb db;
    CHECK(db.FindDocuments("123 !!!").empty());
}

TEST_CASE("remove existing document")
{
    PrepareDir();
    DocumentDb db;
    fs::path file = WriteFile("a.txt", "hello");
    db.AddDocument(file);

    CHECK(db.RemoveDocument(file) == true);
    CHECK(db.FindDocuments("hello").empty());
}

TEST_CASE("remove missing document")
{
    PrepareDir();
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "hello"));

    CHECK(db.RemoveDocument(TEST_DIR / "other.txt") == false);
    CHECK(db.FindDocuments("hello").size() == 1);
}

TEST_CASE("remove directory")
{
    PrepareDir();
    fs::create_directories(TEST_DIR / "sub");
    DocumentDb db;
    db.AddDocument(WriteFile("a.txt", "hello"));
    db.AddDocument(WriteFile("b.txt", "hello"));
    db.AddDocument(WriteFile("sub/c.txt", "hello"));

    db.RemoveDirectory(TEST_DIR);

    SearchResults results = db.FindDocuments("hello");
    REQUIRE(results.size() == 1);
    CHECK(results[0].docPath.filename() == "c.txt");
}

TEST_CASE("re-added document gets new id")
{
    PrepareDir();
    DocumentDb db;
    fs::path file = WriteFile("a.txt", "hello");
    db.AddDocument(file);
    DocumentId firstId = db.FindDocuments("hello")[0].docId;

    db.RemoveDocument(file);
    db.AddDocument(file);

    CHECK(db.FindDocuments("hello")[0].docId != firstId);
}

void AddFiles(DocumentDb& db, std::vector<fs::path> files)
{
    for (const fs::path& file : files)
    {
        db.AddDocument(file);
    }
}

void AddSameFileManyTimes(DocumentDb& db, fs::path file)
{
    for (int i = 0; i < 100; ++i)
    {
        db.AddDocument(file);
    }
}

void SearchManyTimes(DocumentDb& db, std::atomic<int>& errors)
{
    for (int i = 0; i < 500; ++i)
    {
        SearchResults results = db.FindDocuments("hello world");
        for (const SearchResultItem& item : results)
        {
            if (item.relevance != 2.0)
            {
                ++errors;
            }
        }
    }
}

void AddAndRemoveManyTimes(DocumentDb& db, fs::path file)
{
    for (int i = 0; i < 200; ++i)
    {
        db.AddDocument(file);
        db.RemoveDocument(file);
    }
}

TEST_CASE("many threads add different files")
{
    PrepareDir();
    DocumentDb db;
    std::vector<fs::path> files1;
    std::vector<fs::path> files2;
    for (int i = 0; i < 20; ++i)
    {
        files1.push_back(WriteFile("x" + std::to_string(i) + ".txt", "hello"));
        files2.push_back(WriteFile("y" + std::to_string(i) + ".txt", "hello"));
    }

    std::thread t1(AddFiles, std::ref(db), files1);
    std::thread t2(AddFiles, std::ref(db), files2);
    t1.join();
    t2.join();

    CHECK(db.FindDocuments("hello").size() == 40);
}

TEST_CASE("many threads search at the same time")
{
    PrepareDir();
    DocumentDb db;
    for (int i = 0; i < 10; ++i)
    {
        db.AddDocument(WriteFile("f" + std::to_string(i) + ".txt", "hello world"));
    }

    std::atomic<int> errors{ 0 };
    std::thread t1(SearchManyTimes, std::ref(db), std::ref(errors));
    std::thread t2(SearchManyTimes, std::ref(db), std::ref(errors));
    std::thread t3(SearchManyTimes, std::ref(db), std::ref(errors));
    t1.join();
    t2.join();
    t3.join();

    CHECK(errors == 0);
}

TEST_CASE("same file added from many threads")
{
    PrepareDir();
    DocumentDb db;
    fs::path file = WriteFile("a.txt", "hello");

    std::thread t1(AddSameFileManyTimes, std::ref(db), file);
    std::thread t2(AddSameFileManyTimes, std::ref(db), file);
    std::thread t3(AddSameFileManyTimes, std::ref(db), file);
    t1.join();
    t2.join();
    t3.join();

    CHECK(db.FindDocuments("hello").size() == 1);
}

TEST_CASE("search while adding and removing")
{
    PrepareDir();
    DocumentDb db;
    fs::path file = WriteFile("a.txt", "hello world");

    std::atomic<int> errors{ 0 };
    std::thread searcher(SearchManyTimes, std::ref(db), std::ref(errors));
    std::thread writer(AddAndRemoveManyTimes, std::ref(db), file);
    searcher.join();
    writer.join();

    CHECK(errors == 0);
}

TEST_CASE("add_dir and wait")
{
    PrepareDir();
    for (int i = 0; i < 20; ++i)
    {
        WriteFile("f" + std::to_string(i) + ".txt", "hello");
    }
    WriteFile("special.txt", "unique");

    std::string output = RunCommands(
        "add_dir " + TEST_DIR.string() + "\n"
        "wait\n"
        "find unique\n"
        "exit\n");

    CHECK(output.find("Indexing started") != std::string::npos);
    CHECK(output.find("Indexing completed") != std::string::npos);
    CHECK(output.find("special.txt") != std::string::npos);
}

TEST_CASE("find works while indexing")
{
    PrepareDir();
    for (int i = 0; i < 100; ++i)
    {
        WriteFile("f" + std::to_string(i) + ".txt", "hello");
    }

    std::string output = RunCommands(
        "add_dir " + TEST_DIR.string() + "\n"
        "find hello\n"
        "wait\n"
        "find hello\n"
        "exit\n");

    std::size_t count = 0;
    std::size_t pos = output.find("Search took");
    
    while (pos != std::string::npos)
    {
        ++count;
        pos = output.find("Search took", pos + 1); 
    }

    CHECK(count == 2);
}

TEST_CASE("exit during indexing")
{
    PrepareDir();
    for (int i = 0; i < 200; ++i)
    {
        WriteFile("f" + std::to_string(i) + ".txt", "hello hello hello");
    }

    std::string output = RunCommands(
        "add_dir " + TEST_DIR.string() + "\n"
        "exit\n");

    CHECK(output.find("Indexing started") != std::string::npos);
}

TEST_CASE("error messages")
{
    std::string output = RunCommands(
        "add_dir /no/dir\n"
        "find 123\n"
        "bogus\n"
        "exit\n");

    CHECK(output.find("error: path not found") != std::string::npos);
    CHECK(output.find("error: empty query") != std::string::npos);
    CHECK(output.find("error: unknown command") != std::string::npos);
}