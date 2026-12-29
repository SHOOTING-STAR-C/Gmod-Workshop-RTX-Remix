// A copy of the RTX package's engine guard as native/compatibility.cpp asks it: which shaders draw. Tests only (installation_tests.cpp).
static int family=0;
extern "C" __declspec(dllexport) int NativeLoaderSourceMaterialV1(int){return family;}
extern "C" __declspec(dllexport) void fixtureFamily(int value){family=value;}
