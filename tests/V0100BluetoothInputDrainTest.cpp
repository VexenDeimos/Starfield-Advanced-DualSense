#include <StarfieldDualSense/BluetoothInputDrain.h>
#include <optional>
#include <vector>
#include <cstdlib>
#include <iostream>
using namespace std::chrono_literals;
void check(bool b, const char* m) { if (!b) { std::cerr << "FAIL: " << m << '\n'; std::exit(1); } }
int main() {
    using sds::drainBluetoothInput;
    using Clock = std::chrono::steady_clock;
    Clock::time_point t{};
    auto clock = [&]{return t;};
    auto running = []{return true;};
    std::vector<int> seen;
    std::vector<int> reports{0,1,0,1,0};
    std::size_t i=0;
    auto consume=[&](int v){seen.push_back(v);};
    auto result=drainBluetoothInput([&]()->std::optional<int>{if(i==reports.size())return {};return reports[i++];},consume,clock,running);
    check(result.reports==5 && !result.budgetReached && seen==reports,"ordered press-release processing");
    int polls=0;
    result=drainBluetoothInput([&]()->std::optional<int>{++polls;return {};},consume,clock,running);
    check(result.reports==0 && polls==1 && !result.budgetReached,"pending read exits without spinning");
    seen.clear();
    result=drainBluetoothInput([&]()->std::optional<int>{return 1;},consume,clock,running);
    check(result.reports==16 && result.budgetReached && seen.size()==16,"count budget");
    seen.clear();
    result=drainBluetoothInput([&]()->std::optional<int>{t+=1ms;return 1;},consume,clock,running);
    check(result.reports==2 && result.budgetReached,"time budget");
    seen.clear();
    result=drainBluetoothInput([&]()->std::optional<int>{return 1;},consume,clock,[&]{return seen.size()<3;});
    check(result.reports==3 && !result.budgetReached,"disconnect or stop ends drain");
    polls=0;
    result=drainBluetoothInput([&]()->std::optional<int>{++polls;return 1;},consume,clock,[]{return false;});
    check(!polls && !result.reports,"no reads after stop");
    std::cout<<"PASS: ordered report consumption, pending read, count/time bounds, disconnect and stop\n";
}
