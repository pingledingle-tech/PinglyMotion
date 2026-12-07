// 7 Dec 2026 (owner's script checker gap 1): a panel with buttons on its faces reads where the touch hit
default
{
    touch_start(integer n)
    {
        integer face = llDetectedTouchFace(0);
        vector st = llDetectedTouchST(0);
        if (face == TOUCH_INVALID_FACE) { llOwnerSay("no face"); return; }
        string button = "left";
        if (st.x > 0.5) button = "right";
        llOwnerSay("face " + (string)face + " " + button + " st " + (string)st + " uv " + (string)llDetectedTouchUV(0)
            + " pos " + (string)llDetectedTouchPos(0) + " normal " + (string)llDetectedTouchNormal(0));
    }
}
