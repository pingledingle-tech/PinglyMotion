// job 1 of the 6 Dec script checker list: a menu with 14 buttons. Second Life shows
// "llDialog: button list too long" in the script warning window, so the test must fail.
list BUTTONS = ["1", "2", "3", "4", "5", "6", "7", "8", "9", "10", "11", "12", "13", "14"];

default
{
    touch_start(integer total)
    {
        llDialog(llDetectedKey(0), "Pick a number", BUTTONS, -55);
        llOwnerSay("Menu sent");
    }
}
