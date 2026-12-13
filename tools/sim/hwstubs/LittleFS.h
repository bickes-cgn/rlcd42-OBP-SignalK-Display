#pragma once
#include "esp32_stub.h"
struct StubFs;
struct File {
    StubFs *fs = nullptr;
    std::string name;
    bool ok = false;
    bool writing = false;
    std::string data;
    operator bool() const { return ok; }
    String readString() { return String(data.c_str()); }
    size_t print(const String &s) { data += s.c_str(); return s.length(); }
    void close();
};
struct StubFs {
    std::map<std::string, std::string> files;
    bool begin(bool = false) { return true; }
    File open(const char *name, const char *mode) {
        File f;
        f.fs = this;
        f.name = name;
        f.writing = mode[0] == 'w';
        f.ok = f.writing || files.count(name);
        if (!f.writing && f.ok) f.data = files[name];
        return f;
    }
    bool remove(const char *name) { return files.erase(name) > 0; }
    bool rename(const char *a, const char *b) {
        if (!files.count(a)) return false;
        files[b] = files[a];
        files.erase(a);
        return true;
    }
};
inline void File::close() { if (writing && fs) fs->files[name] = data; }
extern StubFs LittleFS;
