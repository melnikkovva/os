#include <opencv2/opencv.hpp>
#include <algorithm>
#include <filesystem>
#include <iomanip>
#include <iostream>
#include <optional>
#include <atomic>
#include <sstream>
#include <string>
#include <cmath>
#include <thread>
#include <vector>
#include <cctype>

constexpr int TARGET_WIDTH = 256;
constexpr int TARGET_HEIGHT = 256;

struct Result
{
    double mse;
    std::string path;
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

    imgLinear.convertTo(imgLinear, CV_32FC3, 255.0);
    return imgLinear;
}

cv::Mat Resize(const cv::Mat& img)
{
    cv::Mat imgResize;
    cv::resize(img, imgResize, cv::Size(TARGET_WIDTH, TARGET_HEIGHT), 0, 0, cv::INTER_LINEAR);
    return imgResize;
}

cv::Mat Preprocess(const std::string& path)
{
    return Resize(ConvertToLinear(ConvertImage(DownloadImage(path))));
}

double CalculateMSE(const cv::Mat& query, const cv::Mat& candidate)
{
    double sum = 0.0;
    const int totalValues = query.rows * query.cols * 3;

    for (int y = 0; y < query.rows; ++y)
    {
        const cv::Vec3f* q = query.ptr<cv::Vec3f>(y);
        const cv::Vec3f* c = candidate.ptr<cv::Vec3f>(y);

        for (int x = 0; x < query.cols; ++x)
        {
            for (int channel = 0; channel < 3; ++channel)
            {
                double diff = q[x][channel] - c[x][channel]; 
                sum += diff * diff;
            }
        }
    }
    return sum / totalValues;
}

void WorkerFunction(const cv::Mat& query,
    const std::vector<std::string>& files,
    std::atomic<std::size_t>& nextIndex,
    std::vector<Result>& localResults)
{
    while (true)
    {
        const std::size_t i = nextIndex.fetch_add(1);
        if (i >= files.size())
        {
            break;
        }

        const std::string& path = files[i];
        try
        {
            cv::Mat candidate = Preprocess(path);
            localResults.push_back({ CalculateMSE(query, candidate), path });
        }
        catch (const std::exception& e)
        {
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
    return ext == ".png" || ext == ".jpeg";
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
    return files;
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

bool ParseInput(const std::string& line, std::string& queryPath,
    std::size_t& threads, std::string& directory,
    std::optional<std::size_t>& top, std::optional<double>& threshold)
{
    std::vector<std::string> args;
    std::istringstream stream(line);
    std::string token;

    while (stream >> std::quoted(token))
    {
        args.push_back(token);
    }

    if (!args.empty() && args[0] == "mt-img-sim")
    {
        args.erase(args.begin());
    }

    if (args.size() < 2)
    {
        std::cerr << "Usage: mt-img-sim QUERY_IMAGE INPUT_DIR -j NUM_THREADS --top K --threshold T\n";
        return false;
    }

    queryPath = args[0];
    directory = args[1];

    for (std::size_t i = 2; i < args.size(); ++i)
    {
        const std::string& arg = args[i];

        if ((arg == "-j" || arg == "--threads") && i + 1 < args.size())
        {
            if (!ParseUnsigned(args[++i], threads))
            {
                std::cerr << "Invalid thread count\n";
                return false;
            }
        }
        else if (arg == "--top" && i + 1 < args.size())
        {
            std::size_t k = 0;
            if (!ParseUnsigned(args[++i], k))
            {
                std::cerr << "Invalid top K value\n";
                return false;
            }
            top = k;
        }
        else if (arg == "--threshold" && i + 1 < args.size())
        {
            try
            {
                const std::string& value = args[++i];
                std::size_t used = 0;
                double t = std::stod(value, &used);
                if (used != value.size() || !std::isfinite(t) || t < 0.0)
                {
                    std::cerr << "Invalid threshold\n";
                    return false;
                }
                threshold = t;
            }
            catch (...)
            {
                std::cerr << "Invalid threshold\n";
                return false;
            }
        }
        else
        {
            std::cerr << "Unknown argument: " << arg << '\n';
            return false;
        }
    }

    if (!top && !threshold)
    {
        std::cerr << "Specify --top and/or --threshold\n";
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

    std::string queryPath;
    std::string directory;
    std::size_t numberThreads = 1;
    std::optional<std::size_t> top;
    std::optional<double> threshold;

    if (!ParseInput(line, queryPath, numberThreads, directory, top, threshold))
    {
        return 1;
    }

    cv::setNumThreads(1);

    cv::Mat query;
    try
    {
        query = Preprocess(queryPath);
    }
    catch (const std::exception& e)
    {
        std::cerr << e.what() << '\n';
        return 1;
    }

    std::vector<std::string> files;
    try
    {
        files = CollectFiles(directory);
    }
    catch (const std::exception& e)
    {
        std::cerr << "Failed to read directory: " << e.what() << '\n';
        return 1;
    }

    std::vector<std::vector<Result>> localResults(numberThreads);
    std::atomic<std::size_t> nextIndex = 0;

    {
        std::vector<std::jthread> threads;
        threads.reserve(numberThreads);
        for (std::size_t i = 0; i < numberThreads; ++i)
        {
            threads.emplace_back(WorkerFunction, std::cref(query), std::cref(files), std::ref(nextIndex), std::ref(localResults[i]));
        }
    } 

    std::vector<Result> all;
    for (const auto& local : localResults)
    {
        all.insert(all.end(), local.begin(), local.end());
    }

    std::sort(all.begin(), all.end(), [](const Result& a, const Result& b)
    {
        if (a.mse != b.mse) return a.mse < b.mse;
        return a.path < b.path;
    });

    std::size_t printed = 0;
    std::cout << std::fixed << std::setprecision(1);
    for (const auto& r : all)
    {
        if (top && printed >= *top) break;
        if (threshold && r.mse > *threshold) break; 
        std::cout << r.mse << "  " << r.path << '\n';
        ++printed;
    }

    return 0;
}
// доработать программу так чтобы нормированное значение менять не приходиломь, время выводить, больше картинок
// зачем в линейное переводить