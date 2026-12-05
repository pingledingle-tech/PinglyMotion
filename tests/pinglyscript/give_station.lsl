// WP-09 parts 3 and 4 example: a station that rezzes a carrot with a serial number when touched.
default
{
    touch_start(integer n)
    {
        llRezObjectWithParams("Carrot", [REZ_POS, <1.0, 0.0, 0.0>, TRUE, FALSE,
            REZ_PARAM, 1, REZ_PARAM_STRING, "SN-1"]);
    }
}
