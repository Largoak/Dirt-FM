// Test double used only in a temporary host directory.
#include "modloader.h"
static const MLApi* api;
extern "C" __declspec(dllexport) void Configure(const MLApi* supplied){api=supplied;}
extern "C" __declspec(dllexport) const MLApi* ModLoaderApi(int v){return api&&v==5?api:nullptr;}
