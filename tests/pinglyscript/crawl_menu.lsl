// WP-29 crawl test: a small HUD menu, each button shows one behaviour the crawler must find.
integer channel = -7001;
integer toggle = FALSE;
float hover = 1.5;

mainMenu(key id)
{
    llDialog(id, "Main menu", ["Settings", "Hover", "Say hi", "Silent", " ", "Crash", "Close"], channel);
}

settingsMenu(key id)
{
    string box = "[ ]";
    if (toggle) box = "[x]";
    llDialog(id, "Settings", [box + " Sound", "Name", "◀ Back"], channel);
}

hoverMenu(key id)
{
    llDialog(id, "Hover " + (string)hover + " cm", ["+", "-", "Close"], channel);
}

default
{
    state_entry()
    {
        llListen(channel, "", NULL_KEY, "");
    }

    touch_start(integer n)
    {
        mainMenu(llDetectedKey(0));
    }

    listen(integer ch, string name, key id, string msg)
    {
        if (msg == "Settings") settingsMenu(id);
        else if (msg == "Hover") hoverMenu(id);
        else if (msg == "Say hi") llOwnerSay("Hi!");
        else if (msg == "◀ Back") mainMenu(id);
        else if (llSubStringIndex(msg, "Sound") >= 0)
        {
            toggle = !toggle;
            settingsMenu(id);
        }
        else if (msg == "Name") llTextBox(id, "Type your name", channel);
        else if (msg == "+") { hover += 0.1; hoverMenu(id); }
        else if (msg == "-") { hover -= 0.1; hoverMenu(id); }
        else if (msg == "Close") llOwnerSay("Closed.");
        else if (msg == "Silent") { }
        else if (msg == "Crash") { integer zero = 0; llOwnerSay((string)(1 / zero)); }
        else if (msg != " ") llOwnerSay("Name set to " + msg);
    }
}
