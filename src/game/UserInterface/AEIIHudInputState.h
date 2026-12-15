#pragma once

namespace AEIIHud
{
    inline int HudCoordinate(int screen, int letterbox, float multiplier, int modifier)
    {
        return static_cast<int>((screen - letterbox) * multiplier) - modifier;
    }

    inline int LowerEditorLetter(int key)
    {
        return key >= 'A' && key <= 'Z' ? key + ('a' - 'A') : key;
    }

    // CApp::OnEvent can call CEvent::OnEvent for the same movement. Only one
    // mouse callback or, failing that, the outer dispatch may deliver it.
    struct MouseMoveDispatch
    {
        unsigned depth = 0;
        bool delivered = false;

        void Begin()
        {
            if (depth++ == 0) delivered = false;
        }

        bool Claim()
        {
            if (!depth) return true;
            if (delivered) return false;
            delivered = true;
            return true;
        }

        bool End()
        {
            return --depth == 0 && !delivered;
        }
    };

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
