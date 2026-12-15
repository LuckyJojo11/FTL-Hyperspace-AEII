#pragma once

namespace AEIIHud
{
    inline int HudCoordinate(int screen, int letterbox, float multiplier, int modifier)
    {
        return static_cast<int>((screen - letterbox) * multiplier) - modifier;
    }

    // Keep ownership of a press until its release, including a click that closes
    // the editor. Mouse movement flags are irrelevant to that ownership.
    struct PointerCapture
    {
        bool down = false;
        bool dragging = false;

        void Press() { down = true; }
        void BeginDrag() { dragging = down; }
        void EndDrag() { dragging = false; }
        bool Release()
        {
            const bool owned = down;
            down = false;
            dragging = false;
            return owned;
        }
    };

    struct EditorFrames
    {
        bool drawn = false;
        bool cursorSeen = false;
        bool preferCursor = false;
        unsigned missed = 0;

        void Begin()
        {
            preferCursor = cursorSeen;
            cursorSeen = false;
            drawn = false;
        }
        bool Claim(bool cursor)
        {
            cursorSeen = cursorSeen || cursor;
            if (drawn || (!cursor && preferCursor)) return false;
            drawn = true;
            return true;
        }
        bool Healthy()
        {
            if (drawn) missed = 0;
            else ++missed;
            return missed < 3;
        }
    };
}
