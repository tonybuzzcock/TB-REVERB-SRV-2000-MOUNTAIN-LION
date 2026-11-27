// Memories.h
// The SRV-2000's memory: 1-32 hold the factory memories (User Manual p.43-48), read
// only, so they're always there to go back to; 33-99 are user memories, written with
// WRITE and each given a name of up to 24 characters. A user memory that has never
// been written holds a copy of a factory memory (33-64 and 65-96 copy 1-32, 97-99
// copy 1-3).
//
// User memories live in one text file so every instance and session shares them:
//   Mac:   ~/Library/Application Support/TB/TB SRV-2000/Memories.txt
//   other: ~/.config/TB/TB SRV-2000/Memories.txt
// The TBSRV_MEMORY_FILE environment variable overrides the location (tests).
// Plain C++98. File access only on the editor's thread, never in audio.

#ifndef TBSRV_MEMORIES_H
#define TBSRV_MEMORIES_H

#include "Params.h"

#include <string>

namespace tbsrv
{

enum { kMaxMemoryName = 24, kNumMemoryParams = kNumParams - kFirstMemoryParam, kNumUser = kNumMemories - kFirstUser + 1 };

class MemoryStore
{
public:
    MemoryStore();

    void setPath (const std::string& p) { path = p; }
    const std::string& getPath() const { return path; }
    static std::string defaultPath();

    bool load();                    // re-reads the file; missing file = nothing written yet
    bool save() const;

    // Memory numbers 1..99
    static bool isUser (int number) { return number >= kFirstUser && number <= kNumMemories; }
    static int  factoryIndexFor (int number);              // the factory memory 0..31 it holds unwritten
    bool written (int number) const;
    // Every memory parameter (kMode..) for a memory; other entries left alone
    void get (int number, float values[kNumParams]) const;
    std::string name (int number) const;
    // User memories only; put() keeps the name unless one is set later
    bool put (int number, const float values[kNumParams]);
    bool setName (int number, const std::string& n);

    static std::string cleanName (const std::string& in);

private:
    std::string path;
    bool used[kNumUser];
    std::string names[kNumUser];
    float vals[kNumUser][kNumMemoryParams];
};

} // namespace tbsrv

#endif
