#pragma once
#include "devices.h"
#include <windows.h>
#include <set>
#include <utility>

namespace hsc {
using Claims=std::set<std::pair<unsigned short,unsigned short>>;
enum class State { Missing, Disabled, Checking, Ready, Empty, Invalid, Failed, Timeout, Cancelled };
struct Report {
    State state=State::Missing;
    std::vector<DeviceStatus> devices;
    size_t native=0;
};
Report Poll(const Claims& native,HANDLE stop,HANDLE refresh);
}
