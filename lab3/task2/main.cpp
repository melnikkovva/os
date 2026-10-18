#include <opencv2/opencv.hpp>
#include <algorithm>
#include <filesystem>
#include <iostream>
#include <mutex>
#include <atomic>
#include <cctype>
#include <sstream>
#include <iomanip>
#include <string>
#include <thread>
#include <cmath>
#include <vector>

constexpr int MAX_WIDTH = 100000;
constexpr int MAX_HEIGHT = 100000;

struct Task
{
    std::string input;
    std::string output;
};

cv::Mat DownloadImage(const std::string& imagePath)
{
    cv::Mat imgBgr = cv::imread(imagePath, cv::IMREAD_COLOR);
    if (imgBgr.empty())
    {
        throw std::runtime_error("Failed to load image: " + imagePath);
    }
    return imgBgr;
}

cv::Mat ConvertImage(const cv::Mat& imgBgr)
{
    cv::Mat imgRgb;
    cv::cvtColor(imgBgr, imgRgb, cv::COLOR_BGR2RGB);
    return imgRgb;
}

cv::Mat ConvertToLinear(const cv::Mat& imgRgb)
{
    cv::Mat imgFloat;
    imgRgb.convertTo(imgFloat, CV_32FC3, 1.0 / 255.0);

    cv::Mat imgLinear;
    cv::pow(imgFloat, 2.2, imgLinear);
    return imgLinear;
}

cv::Mat Resize(const cv::Mat& img, const cv::Size& size)
{
    cv::Mat imgResize;
    cv::resize(img, imgResize, size, 0, 0, cv::INTER_LINEAR);
    return imgResize;
}

cv::Mat ConvertToSrgb(const cv::Mat& imgLinear)
{
    cv::Mat imgFloat;
    cv::pow(imgLinear, 1.0 / 2.2, imgFloat);

    cv::Mat img8;
    imgFloat.convertTo(img8, CV_8UC3, 255.0);
    return img8;
}

void SaveImage(const cv::Mat& imgRgb, const std::string& path)
{
    cv::Mat imgBgr;
    cv::cvtColor(imgRgb, imgBgr, cv::COLOR_RGB2BGR); 
    if (!cv::imwrite(path, imgBgr))                  
    {
        throw std::runtime_error("Failed to save image: " + path);
    }
}

void ProcessFile(const Task& task, const cv::Size& size)
{
    cv::Mat rgb = ConvertImage(DownloadImage(task.input));
    cv::Mat thumb = ConvertToSrgb(Resize(ConvertToLinear(rgb), size));
    SaveImage(thumb, task.output);
}

void WorkerFunction(const std::vector<Task>& tasks,
    const cv::Size& size,
    std::atomic<std::size_t>& nextIndex,
    std::atomic<std::size_t>& okCount,
    std::atomic<std::size_t>& failedCount,
    std::mutex& logMutex)
{
    while (true)
    {
        const std::size_t i = nextIndex.fetch_add(1);
        if (i >= tasks.size())
        {
            break;
        }

        try
        {
            ProcessFile(tasks[i], size);
            ++okCount;
        }
        catch (const std::exception& e)
        {
            ++failedCount;
            std::lock_guard<std::mutex> lock(logMutex);
            std::cerr << "Warning: " << e.what() << '\n';
        }
    }
}

bool IsImageFile(const std::filesystem::path& p)
{
    std::string ext = p.extension().string();
    std::transform(ext.begin(), ext.end(), ext.begin(), [](unsigned char c)
    {
        return static_cast<char>(std::tolower(c));
    });
    return ext == ".png" || ext == ".jpg" || ext == ".jpeg";
}

std::vector<std::string> CollectFiles(const std::string& directory)
{
    std::vector<std::string> files;
    for (const auto& entity : std::filesystem::recursive_directory_iterator(directory))
    {
        if (entity.is_regular_file() && IsImageFile(entity.path()))
        {
            files.push_back(entity.path().string());
        }
    }
    std::sort(files.begin(), files.end());
    return files;
}

std::string MakeOutputPath(const std::string& inputDir, const std::string& outputDir, const std::string& file)
{
    const std::filesystem::path rel = std::filesystem::relative(file, inputDir);
    const std::filesystem::path out = std::filesystem::path(outputDir) / rel.parent_path() / (rel.stem().string() + "_thumb.png");
    return out.string();
}

bool ParseUnsigned(const std::string& value, std::size_t& out)
{
    if (value.empty() || !std::isdigit(static_cast<unsigned char>(value[0])))
    {
        return false;
    }
    try
    {
        std::size_t used = 0;
        unsigned long long parsed = std::stoull(value, &used);
        if (used != value.size() || parsed == 0)
        {
            return false;
        }
        out = static_cast<std::size_t>(parsed);
        return true;
    }
    catch (...)
    {
        return false;
    }
}

bool ParseSize(const std::string& value, cv::Size& size)
{
    const std::size_t pos = value.find_first_of("xX");
    if (pos == std::string::npos)
    {
        return false;
    }

    std::size_t w = 0;
    std::size_t h = 0;
    if (!ParseUnsigned(value.substr(0, pos), w) || !ParseUnsigned(value.substr(pos + 1), h))
    {
        return false;
    }
    if (w > MAX_WIDTH || h > MAX_HEIGHT)
    {
        return false;
    }

    size = cv::Size(static_cast<int>(w), static_cast<int>(h));
    return true;
}

bool ParseInput(const std::string& line, std::string& inputDir, std::string& outputDir, cv::Size& size, std::size_t& threads)
{
    std::vector<std::string> args;
    std::istringstream stream(line);
    std::string token;

    while (stream >> std::quoted(token))
    {
        args.push_back(token);
    }

    if (!args.empty() && args[0] == "thumbgen")
    {
        args.erase(args.begin());
    }

    if (args.size() < 2)
    {
        std::cerr << "Usage: thumbgen INPUT_DIR OUTPUT_DIR --size=WxH -j NUM_THREADS\n";
        return false;
    }

    inputDir = args[0];
    outputDir = args[1];

    bool hasSize = false;
    const std::string sizePrefix = "--size=";

    for (std::size_t i = 2; i < args.size(); ++i)
    {
        const std::string& arg = args[i];

        if (arg.rfind(sizePrefix, 0) == 0)
        {
            if (!ParseSize(arg.substr(sizePrefix.size()), size))
            {
                std::cerr << "Invalid size\n";
                return false;
            }
            hasSize = true;
        }
        else if ((arg == "-j" || arg == "--threads") && i + 1 < args.size())
        {
            if (!ParseUnsigned(args[++i], threads))
            {
                std::cerr << "Invalid thread count\n";
                return false;
            }
        }
        else
        {
            std::cerr << "Unknown argument: " << arg << '\n';
            return false;
        }
    }

    if (!hasSize)
    {
        std::cerr << "Specify --size=WxH\n";
        return false;
    }
    return true;
}

int main()
{
    std::string line;
    if (!std::getline(std::cin, line))
    {
        return 1;
    }

    std::string inputDir;
    std::string outputDir;
    cv::Size size;
    std::size_t numberThreads = 1;

    if (!ParseInput(line, inputDir, outputDir, size, numberThreads))
    {
        return 1;
    }

    cv::setNumThreads(1);

    std::vector<std::string> files;
    try
    {
        files = CollectFiles(inputDir);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Failed to read directory: " << e.what() << '\n';
        return 1;
    }

    std::vector<Task> tasks;
    tasks.reserve(files.size());

    std::error_code ec;

    std::filesystem::create_directories(outputDir, ec);
    if (ec)
    {
        std::cerr << "Failed to create output directory '" << outputDir << "': " << ec.message() << '\n';
        return 1;
    }

    for (const std::string& file : files)
    {
        std::string outPath;
        try
        {
            outPath = MakeOutputPath(inputDir, outputDir, file);
        }
        catch (const std::exception& e)
        {
            std::cerr << "Skipping '" << file << "': cannot build output path: " << e.what() << '\n';
            continue;
        }

        ec.clear();
        std::filesystem::create_directories(std::filesystem::path(outPath).parent_path(), ec);
        if (ec)
        {
            std::cerr << "Skipping '" << file << "': cannot create '"
                    << std::filesystem::path(outPath).parent_path().string()
                    << "': " << ec.message() << '\n';
            continue;
        }

        tasks.push_back({ std::move(file), std::move(outPath) });
    }

    std::atomic<std::size_t> nextIndex = 0;
    std::atomic<std::size_t> succesCount = 0;
    std::atomic<std::size_t> failedCount = 0;
    std::mutex logMutex; // осинкстрим

    {
        std::vector<std::jthread> threads;
        threads.reserve(numberThreads);
        for (std::size_t i = 0; i < numberThreads; ++i)
        {
            threads.emplace_back(WorkerFunction, std::cref(tasks), std::cref(size),
                std::ref(nextIndex), std::ref(succesCount), std::ref(failedCount), std::ref(logMutex));
        }
    } 
    std::cout << "processed=" << succesCount << " failed=" << failedCount << '\n';
}
//больше изображений