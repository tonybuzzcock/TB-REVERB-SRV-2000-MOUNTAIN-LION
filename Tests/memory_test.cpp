// memory_test.cpp
// The memory store: factory memories 1-32 read only, user memories 33-99 written and
// named, unwritten user memories holding a copy of a factory memory.

#include "../Source/VST2/Memories.h"
#include "../Source/DSP/Factory.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

using namespace tbsrv;

static int failures = 0;
static void check (bool ok, const char* what)
{
    std::printf ("  %s  %s\n", ok ? "ok  " : "FAIL", what);
    if (! ok) ++failures;
}

int main()
{
    const std::string path = "/tmp/tbsrv_memory_test/sub/Memories.txt";
    std::remove (path.c_str());
    std::printf ("Memory store\n");
    MemoryStore a;
    a.setPath (path);
    check (! a.load(), "no file yet: nothing written");
    check (a.name (1) == "VOCAL I" && a.name (32) == "BACKWARDS REVERB", "factory names 1 and 32");
    check (a.name (33) == "VOCAL I" && a.name (65) == "VOCAL I" && a.name (35) == "LARGE HALL" && a.name (99) == "LARGE HALL",
           "unwritten user memories copy the factory ones (33-64, 65-96, 97-99)");
    float v[kNumParams], w[kNumParams], f[kNumParams];
    for (int i = 0; i < kNumParams; ++i) v[i] = w[i] = 0.0f;
    a.get (3, v);
    factoryValues (2, f);
    bool same = true;
    for (int i = kFirstMemoryParam; i < kNumParams; ++i) if (v[i] != f[i]) same = false;
    check (same, "a factory memory loads its values");
    check (! a.put (3, v), "factory memories can't be written");

    for (int i = kFirstMemoryParam; i < kNumParams; ++i) v[i] = (float) ((i * 37) % 101) / 100.0f;
    check (a.put (40, v), "write user memory 40");
    check (a.name (40) == "SMALL ROOM (I)", "a first write keeps the copied memory's name");
    check (a.setName (40, "  My\tBig\nHall  "), "rename it");
    check (a.name (40) == "My Big Hall", "names are cleaned to one trimmed line");
    check (! a.setName (41, "x"), "an unwritten memory can't be renamed");
    a.setName (40, "ABCDEFGHIJKLMNOPQRSTUVWXYZ0123");
    check (a.name (40) == "ABCDEFGHIJKLMNOPQRSTUVWX", "names are cut to 24 characters");
    a.setName (40, "SNARE ROOM");
    check (a.save(), "save creates the folders and the file");

    MemoryStore b;
    b.setPath (path);
    check (b.load(), "a second instance reads the file");
    check (b.written (40) && ! b.written (41), "it sees which memories are written");
    b.get (40, w);
    bool round = true;
    for (int i = kFirstMemoryParam; i < kNumParams; ++i) if (std::fabs (w[i] - v[i]) > 1e-5f) round = false;
    check (round, "values round-trip");
    check (b.name (40) == "SNARE ROOM", "the name round-trips");
    for (int i = kFirstMemoryParam; i < kNumParams; ++i) v[i] = 0.25f;
    b.put (40, v);
    check (b.name (40) == "SNARE ROOM", "re-writing keeps the name");

    FILE* fp = std::fopen (path.c_str(), "w");
    std::fprintf (fp, "TBSRV2000-MEMORIES 1\nmem 50: 0.5 1\nname 50: SHORT\nmem 7: 0.1\n");
    std::fclose (fp);
    MemoryStore c;
    c.setPath (path);
    c.load();
    c.get (50, w);
    check (c.written (50) && c.name (50) == "SHORT" && w[kMode] == 0.5f && w[kRoomSim] == 1.0f
           && w[kPreDly] == defaultNorm (kPreDly), "short lines load, missing values take defaults");
    check (! c.written (7), "a line for a factory memory is ignored");

    std::printf ("\n%s (%d failure%s)\n", failures ? "FAILED" : "ALL MEMORY CHECKS PASSED", failures, failures == 1 ? "" : "s");
    return failures ? 1 : 0;
}
