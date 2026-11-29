#include <algorithm>
#include <chrono>
#include <cstddef>
#include <cstdint>
#include <functional>
#include <iostream>
#include <mutex>
#include <numeric>
#include <random>
#include <thread>
#include <vector>

using Money = std::int64_t;

constexpr std::size_t AccountCount = 1'000;
constexpr Money InitialBalance = 1'000'000;
constexpr int ThreadCount = 10;
constexpr int TransfersPerThread = 1'000'000;
constexpr Money MaxTransferAmount = 1'000'000;

struct Account
{
    std::mutex mutex;
    Money balance = InitialBalance;
};

void Transfer(std::vector<Account>& accounts, std::size_t from, std::size_t to, Money amount)
{
    std::scoped_lock lock(accounts[from].mutex, accounts[to].mutex); //что будет если лок вызовет когда другой уже лок

    if (accounts[from].balance >= amount)
    {
        accounts[from].balance -= amount;
        accounts[to].balance += amount;
    }
}

void Worker(std::vector<Account>& accounts, unsigned workerId)
{
    std::mt19937_64 random{0xC0FFEEu + workerId};
    std::uniform_int_distribution<std::size_t> accountDist(0, accounts.size() - 1);
    std::uniform_int_distribution<Money> amountDist(1, MaxTransferAmount);

    for (int i = 0; i < TransfersPerThread; ++i)
    {
        const auto from = accountDist(random);
        auto to = accountDist(random);
        while (to == from)
        {
            to = accountDist(random);
        }

        Transfer(accounts, from, to, amountDist(random));
    }
}

int main()
{
    std::vector<Account> accounts(AccountCount);
    const Money expectedTotal = static_cast<Money>(AccountCount) * InitialBalance;

    const auto start = std::chrono::steady_clock::now();
    std::vector<std::jthread> threads;
    threads.reserve(ThreadCount);

    for (unsigned workerId = 0; workerId < ThreadCount; ++workerId)
    {
        threads.emplace_back(Worker, std::ref(accounts), workerId);
    }
    for (auto& thread : threads)
    {
        thread.join(); 
    }

    const auto elapsed = std::chrono::steady_clock::now() - start;

    Money actualTotal = 0;
    int negativeBalances = 0;
    for (const Account& account : accounts)
    {
        actualTotal += account.balance;
        if (account.balance < 0)
        {
            ++negativeBalances;
        }
    }

    std::cout << "Expected total: " << expectedTotal << '\n';
    std::cout << "Actual total:   " << actualTotal << '\n';
    std::cout << "Negative accounts: " << negativeBalances << '\n';
    std::cout << "Elapsed: "
              << std::chrono::duration_cast<std::chrono::milliseconds>(elapsed).count()
              << " ms\n";

    return (actualTotal == expectedTotal && negativeBalances == 0) ? 0 : 1;
}