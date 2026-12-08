// says hello on channel 5 at start (Test Center: a test that depends on the script order)
default
{
    state_entry()
    {
        llSay(5, "hello");
    }
}
