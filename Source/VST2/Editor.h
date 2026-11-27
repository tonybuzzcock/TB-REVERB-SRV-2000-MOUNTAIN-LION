// Editor.h
// Plain C++ interface between the VST wrapper and the Cocoa editor (PanelView.mm), so
// the wrapper itself stays free of Objective-C. The editor only exists on the Mac;
// elsewhere the plugin reports no editor.

#ifndef TBSRV_EDITOR_H
#define TBSRV_EDITOR_H

namespace tbsrv
{

// The 19" 1U face (482 x 47 mm, 10.3:1) at half the width and twice the height, the same
// 1100 x 402 face as TB SDX-330, then the plugin strip along the bottom
enum { kEditorWidth = 1100, kFaceHeight = 402, kStripHeight = 92, kEditorHeight = kFaceHeight + kStripHeight };

class EditorHost
{
public:
    virtual ~EditorHost() {}
    virtual float getParam (int index) const = 0;
    virtual void  guiBeginEdit (int index) = 0;
    virtual void  guiSetParam (int index, float value) = 0;           // also notifies the host
    virtual void  guiEndEdit (int index) = 0;
    // Level LEDs, dB relative to the unit's nominal level (0 dB LED)
    virtual float getMeterDb() const = 0;

    // Memory (numbers 1..99; 1-32 factory, 33-99 user)
    virtual void  refreshMemories() = 0;                         // re-read the file
    virtual void  memoryName (int number, char* text, int size) const = 0;
    virtual bool  loadMemory (int number) = 0;                   // every memory parameter + Memory (host told)
    virtual bool  writeMemory (int number) = 0;                  // current settings -> user memory
    virtual bool  renameMemory (int number, const char* name) = 0;
    virtual bool  memoryEdited() const = 0;                      // settings differ from the stored memory
};

#if defined(__APPLE__)
void* editorOpen (void* parentView, EditorHost* host);
void  editorClose (void* handle);
#endif

} // namespace tbsrv

#endif
