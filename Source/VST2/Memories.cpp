// Memories.cpp

#include "Memories.h"
#include "../DSP/Factory.h"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <sys/stat.h>
#include <sys/types.h>

namespace tbsrv
{

namespace
{
    const char* const kHeader = "TBSRV2000-MEMORIES 1";

    void makeParentDirs (const std::string& file)
    {
        const std::string::size_type last = file.rfind ('/');
        if (last == std::string::npos || last == 0) return;
        const std::string dir = file.substr (0, last);
        for (std::string::size_type i = 1; i <= dir.size(); ++i)
            if (i == dir.size() || dir[i] == '/')
                mkdir (dir.substr (0, i).c_str(), 0755);
    }
}

// The readout's characters: printable ASCII, one line, trimmed, at most 24
std::string MemoryStore::cleanName (const std::string& in)
{
    std::string out;
    for (std::string::size_type i = 0; i < in.size(); ++i)
    {
        const unsigned char c = (unsigned char) in[i];
        if (c == '\n' || c == '\r' || c == '\t') out += ' ';
        else if (c >= 32 && c < 127) out += (char) c;
    }
    std::string::size_type a = out.find_first_not_of (' ');
    if (a == std::string::npos) return std::string();
    std::string::size_type b = out.find_last_not_of (' ');
    out = out.substr (a, b - a + 1);
    if (out.size() > (std::string::size_type) kMaxMemoryName) out = out.substr (0, kMaxMemoryName);
    return out;
}

MemoryStore::MemoryStore()
    : path (defaultPath())
{
    for (int s = 0; s < kNumUser; ++s)
    {
        used[s] = false;
        for (int i = 0; i < kNumMemoryParams; ++i) vals[s][i] = defaultNorm (kFirstMemoryParam + i);
    }
}

std::string MemoryStore::defaultPath()
{
    const char* over = std::getenv ("TBSRV_MEMORY_FILE");
    if (over && *over) return over;
    const char* home = std::getenv ("HOME");
    std::string base = (home && *home) ? home : "/tmp";
#if defined(__APPLE__)
    return base + "/Library/Application Support/TB/TB SRV-2000/Memories.txt";
#else
    return base + "/.config/TB/TB SRV-2000/Memories.txt";
#endif
}

bool MemoryStore::load()
{
    for (int s = 0; s < kNumUser; ++s) { used[s] = false; names[s].clear(); }
    FILE* f = std::fopen (path.c_str(), "r");
    if (! f) return false;
    static char line[8192];
    while (std::fgets (line, sizeof (line), f))
    {
        int num = -1, n0 = 0;
        if (std::sscanf (line, "name %d:%n", &num, &n0) == 1 && isUser (num) && n0 > 0)
        {
            const char* t = line + n0;
            if (*t == ' ') ++t;
            names[num - kFirstUser] = cleanName (t);
            continue;
        }
        num = -1; n0 = 0;
        if (std::sscanf (line, "mem %d:%n", &num, &n0) != 1 || ! isUser (num) || n0 <= 0) continue;
        float v[kNumMemoryParams];
        for (int i = 0; i < kNumMemoryParams; ++i) v[i] = defaultNorm (kFirstMemoryParam + i);
        const char* s = line + n0;
        for (int i = 0; i < kNumMemoryParams; ++i)
        {
            char* end = 0;
            const double d = std::strtod (s, &end);
            if (end == s) break;                    // older, shorter lines: the rest stay default
            v[i] = (float) clamp01 (d);
            s = end;
        }
        for (int i = 0; i < kNumMemoryParams; ++i) vals[num - kFirstUser][i] = v[i];
        used[num - kFirstUser] = true;
    }
    std::fclose (f);
    return true;
}

bool MemoryStore::save() const
{
    makeParentDirs (path);
    const std::string tmp = path + ".tmp";
    FILE* f = std::fopen (tmp.c_str(), "w");
    if (! f) return false;
    std::fprintf (f, "%s\n", kHeader);
    std::fprintf (f, "# TB SRV-2000 user memories 33-99. One line per written memory: values 0..1 in parameter order from Mode; then its name.\n");
    for (int s = 0; s < kNumUser; ++s)
    {
        if (! used[s]) continue;
        std::fprintf (f, "mem %d:", s + kFirstUser);
        for (int i = 0; i < kNumMemoryParams; ++i) std::fprintf (f, " %.6f", vals[s][i]);
        std::fprintf (f, "\n");
        if (! names[s].empty()) std::fprintf (f, "name %d: %s\n", s + kFirstUser, names[s].c_str());
    }
    std::fclose (f);
    return std::rename (tmp.c_str(), path.c_str()) == 0;
}

bool MemoryStore::written (int number) const
{
    return isUser (number) && used[number - kFirstUser];
}

int MemoryStore::factoryIndexFor (int number)
{
    if (number >= 1 && number <= kNumFactory) return number - 1;
    if (number < 1) return 0;
    return (number - kFirstUser) % kNumFactory;
}

void MemoryStore::get (int number, float values[kNumParams]) const
{
    if (written (number))
    {
        for (int i = 0; i < kNumMemoryParams; ++i) values[kFirstMemoryParam + i] = vals[number - kFirstUser][i];
        return;
    }
    float v[kNumParams];
    factoryValues (factoryIndexFor (number), v);
    for (int i = kFirstMemoryParam; i < kNumParams; ++i) values[i] = v[i];
}

std::string MemoryStore::name (int number) const
{
    if (written (number)) return names[number - kFirstUser];
    return kFactory[factoryIndexFor (number)].name;
}

bool MemoryStore::put (int number, const float values[kNumParams])
{
    if (! isUser (number)) return false;
    if (! used[number - kFirstUser]) names[number - kFirstUser] = name (number);      // keeps the copied preset's name
    for (int i = 0; i < kNumMemoryParams; ++i) vals[number - kFirstUser][i] = (float) clamp01 (values[kFirstMemoryParam + i]);
    used[number - kFirstUser] = true;
    return true;
}

bool MemoryStore::setName (int number, const std::string& n)
{
    if (! written (number)) return false;
    names[number - kFirstUser] = cleanName (n);
    return true;
}

} // namespace tbsrv
