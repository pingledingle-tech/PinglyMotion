// A lamp that no test file runs (pinglyscript suite: the coverage case calls it untested)
integer on = FALSE;

default
{
    touch_start(integer n)
    {
        on = !on;
        llSetText((string)on, <1.0, 1.0, 1.0>, 1.0);
    }
}
