#pragma once

// Optional WDDM scheduling data. Only the benchmark links PDH. Query outside
// the measured interval, after draining the queue. Sum 3D engines of this PID
// (includes presentation, may overlap). A negative value means unavailable.
#ifdef _WIN32
#ifndef NOMINMAX
#define NOMINMAX
#endif
#include <windows.h>
#include <pdh.h>
#include <pdhmsg.h>
#include <string>
#include <vector>
#endif

namespace woe_test {
class GpuTime {
#ifdef _WIN32
    PDH_HQUERY query_{};
    PDH_HCOUNTER counter_{};
public:
    GpuTime() {
        if (PdhOpenQueryW(nullptr,0,&query_)==ERROR_SUCCESS)
            PdhAddEnglishCounterW(query_,L"\\GPU Engine(*)\\Running Time",0,&counter_);
    }
    GpuTime(const GpuTime&)=delete;
    GpuTime& operator=(const GpuTime&)=delete;
    ~GpuTime() { if (query_) PdhCloseQuery(query_); }
    double milliseconds() const {
        if (!counter_ || PdhCollectQueryData(query_)!=ERROR_SUCCESS) return -1;
        DWORD bytes=0,count=0;
        if (PdhGetRawCounterArrayW(counter_,&bytes,&count,nullptr)!=PDH_MORE_DATA) return -1;
        std::vector<PDH_RAW_COUNTER_ITEM_W> data(bytes/sizeof(PDH_RAW_COUNTER_ITEM_W)+1);
        if (PdhGetRawCounterArrayW(counter_,&bytes,&count,data.data())!=ERROR_SUCCESS) return -1;
        const auto prefix=L"pid_"+std::to_wstring(GetCurrentProcessId())+L"_";
        double total=0;
        bool found=false;
        for (DWORD i=0;i<count;++i) {
            const std::wstring name=data[i].szName;
            if (name.find(prefix)!=0 || name.find(L"_engtype_3D")==std::wstring::npos) continue;
            const auto& value=data[i].RawValue;
            if (value.CStatus!=PDH_CSTATUS_VALID_DATA && value.CStatus!=PDH_CSTATUS_NEW_DATA) return -1;
            total+=value.FirstValue*1e-4;
            found=true;
        }
        return found ? total : -1;
    }
#else
public:
    double milliseconds() const { return -1; }
#endif
};
}
