/*
 * Test data for tst_lslgap.cpp (llSignRSA and llVerifyRSA): throw-away RSA keys made for this test with OpenSSL, which protect
 * nothing, and the signatures of "Hello, Avatar!" that OpenSSL made with them (openssl dgst -<hash> -sign). The PEM headers are
 * put together in the test, so no file of the repository holds a complete private key block.
 *
 * Licensed under the GNU General Public License version 2 or later.
 */

#ifndef LSLGAP_RSA_TESTDATA_H
#define LSLGAP_RSA_TESTDATA_H

namespace rsadata
{
const char* const k1024Pkcs8 =
    "MIICdgIBADANBgkqhkiG9w0BAQEFAASCAmAwggJcAgEAAoGBAMCbiuN69ZCV7/5c"
    "N4WEjsUgi0pYazY3FULUH8soVojiHD+Kp++hXTQGrRh3h1JNUmd3sNgoSnyvBtfH"
    "zB/rfUf09O9VZXE+mJg+8oncEAoxq6H8SX+VZJnBFF07trwW/5NKj5Tm3qQeKZ+F"
    "6DH28smj0nnMyOa6RdtBDdKkTMMNAgMBAAECgYATdiP8hEoXx+6uBuddSF2csYMh"
    "ifmbSsmNLR3hSzwjLKWqDfqWDfn67cnDtSApQsLWzZNC5B9SpeTNHNUVTJgl5kgc"
    "l1xZtvYBXwisepjbBCa9B0QEosZM3HXPrMSSyWmOdOkQnAsjTK+DH34XBn4Q7Ovd"
    "WEnaqXprC96J050ByQJBAORlinY4ltVfcq+aAuPO2FNcnsYKguOVWnqyVRlhHLbE"
    "EC1AEDyCt9wigLYi8RK+ohCwdQmeP5AxizZWDTrMK4MCQQDX4rWI7d/tXt11mN/p"
    "5jTYSY3/YxkxvBYcwoT6+FEhb9yNrBYimS8lFFlhPHU2lSJHaHHt9FbHiM+HN0fD"
    "s0IvAkBdVr36SHAj7SjyaK9rqBmyH7TnXF5XYa8jW4P5pj1U19WAmKDKCeXXueX+"
    "CVOaBHw489QwxRJW/FhXMV2gvNW/AkAuUKj5k27zEeMZE48WMxkrPbyFCdGh5eQo"
    "j2LQJO3i6oi6rCyjh5GhttfmEH5lE2GjSDkI/96OOD+tlqKCzbZpAkEAqJut9/jK"
    "MaCyBE5RSeoNJ71S36z55aYFkW2UgVPwwAMt7OifLdER14+oaYcGg0UkVG+ITm8A"
    "I+Bim59r2jTeKg==";

const char* const k1024Pkcs1 =
    "MIICXAIBAAKBgQDAm4rjevWQle/+XDeFhI7FIItKWGs2NxVC1B/LKFaI4hw/iqfv"
    "oV00Bq0Yd4dSTVJnd7DYKEp8rwbXx8wf631H9PTvVWVxPpiYPvKJ3BAKMauh/El/"
    "lWSZwRRdO7a8Fv+TSo+U5t6kHimfhegx9vLJo9J5zMjmukXbQQ3SpEzDDQIDAQAB"
    "AoGAE3Yj/IRKF8furgbnXUhdnLGDIYn5m0rJjS0d4Us8Iyylqg36lg35+u3Jw7Ug"
    "KULC1s2TQuQfUqXkzRzVFUyYJeZIHJdcWbb2AV8IrHqY2wQmvQdEBKLGTNx1z6zE"
    "kslpjnTpEJwLI0yvgx9+FwZ+EOzr3VhJ2ql6awveidOdAckCQQDkZYp2OJbVX3Kv"
    "mgLjzthTXJ7GCoLjlVp6slUZYRy2xBAtQBA8grfcIoC2IvESvqIQsHUJnj+QMYs2"
    "Vg06zCuDAkEA1+K1iO3f7V7ddZjf6eY02EmN/2MZMbwWHMKE+vhRIW/cjawWIpkv"
    "JRRZYTx1NpUiR2hx7fRWx4jPhzdHw7NCLwJAXVa9+khwI+0o8miva6gZsh+051xe"
    "V2GvI1uD+aY9VNfVgJigygnl17nl/glTmgR8OPPUMMUSVvxYVzFdoLzVvwJALlCo"
    "+ZNu8xHjGROPFjMZKz28hQnRoeXkKI9i0CTt4uqIuqwso4eRobbX5hB+ZRNho0g5"
    "CP/ejjg/rZaigs22aQJBAKibrff4yjGgsgROUUnqDSe9Ut+s+eWmBZFtlIFT8MAD"
    "Lezony3REdePqGmHBoNFJFRviE5vACPgYpufa9o03io=";

const char* const k1024PubSpki =
    "MIGfMA0GCSqGSIb3DQEBAQUAA4GNADCBiQKBgQDAm4rjevWQle/+XDeFhI7FIItK"
    "WGs2NxVC1B/LKFaI4hw/iqfvoV00Bq0Yd4dSTVJnd7DYKEp8rwbXx8wf631H9PTv"
    "VWVxPpiYPvKJ3BAKMauh/El/lWSZwRRdO7a8Fv+TSo+U5t6kHimfhegx9vLJo9J5"
    "zMjmukXbQQ3SpEzDDQIDAQAB";

const char* const k1024PubPkcs1 =
    "MIGJAoGBAMCbiuN69ZCV7/5cN4WEjsUgi0pYazY3FULUH8soVojiHD+Kp++hXTQG"
    "rRh3h1JNUmd3sNgoSnyvBtfHzB/rfUf09O9VZXE+mJg+8oncEAoxq6H8SX+VZJnB"
    "FF07trwW/5NKj5Tm3qQeKZ+F6DH28smj0nnMyOa6RdtBDdKkTMMNAgMBAAE=";

const char* const k512Pkcs1 =
    "MIIBOgIBAAJBAKRVEH8XrjSxTDD6d1iFKRHnuHMU/yP2InAp0GwnzXkm6i6gkoum"
    "2oJ2VIFzyCHlXcjhvGNCYfjtnoDb/a3IQEsCAwEAAQJBAImmd1r+Cv44RQoBw1Zy"
    "tCQ7ZVWAkPcehVpOrDbsYEDJ8EJrXwOMrEgmBxt1zT8yXuYWUN3lEkRbts0/6uCB"
    "5AECIQDSrlVL23gkUGRsz4mClLsEM+q53qY2mrQh0Lxq9jqEYQIhAMeubP6w38Vk"
    "8h9/yf93OxKCleejLIvf1pJb2l5C8oQrAiBQKIJNjWBFuMys1b3FEB+jtrkdJQhq"
    "iCv3HbtCmxKioQIgSn4O2WEgyeIj1Y51zCEt33Tp+ZVNLA1gXg94QowVLysCIC0z"
    "VASHEC3BTc/XPp9GdRlgNKoCFLP7AFwEcKAp3K8c";

const char* const k512PubSpki =
    "MFwwDQYJKoZIhvcNAQEBBQADSwAwSAJBAKRVEH8XrjSxTDD6d1iFKRHnuHMU/yP2"
    "InAp0GwnzXkm6i6gkoum2oJ2VIFzyCHlXcjhvGNCYfjtnoDb/a3IQEsCAwEAAQ==";

const char* const ecPrivate =
    "MHcCAQEEILxSLa0Y1VaiMJ4MPLTszfcGVQUpmhr0kDjwYnd8sY+KoAoGCCqGSM49"
    "AwEHoUQDQgAEncaDc4LkzOR/S895ofawhr0t9iBbjYvn9HoIz76ldvdofA0Aty4Y"
    "leNb6lVqhJAqaBwh9j55zQQ4eqSSgU7PvA==";

const char* const sig1024_sha1 =
    "Wu5LI32RN5vCDNqiRYgp5rKX0zymX9h7W0rEvInVsAJ/F6UlfSsvgO6yYgASd/st"
    "fVpxCEiRn+r3xfCMbP0EYMsFmn41vMsmSzox/rARPuZFkCSwgl78MVytCyOXben2"
    "Up63GYCoZ6Q2vksO9wrnXqVOLYstD3v9Ww0ekxvMGMM=";

const char* const sig1024_sha256 =
    "C1fYItDQ+zTbOQl8FTMNQLp2ahKw5IjbGbWt2ifLbbotTNB3EbRd+EEvUXSQOlHC"
    "0xeVfk3F2XGOsXoLt0weV2/lRnKeZ+qZVhmh8W/7oiqT4OeMQ9mkOCS+z4sHDejj"
    "dE7CDkItyau6/emGE3FDLCDnSWFl2NobM9MTf4DbxgA=";

const char* const sig1024_sha384 =
    "B7dkVCHIIy+WEPY/BWNZQj+9YqxlafayWD0twSt2LPp0zef2LBHP4UbSY9DuV+0V"
    "5MWu3o0CB1yLmq+iDrRuU/b40hHb3EDjd48VGsywYdLJQ8lCWN1ZD7jjaDT6NyaC"
    "uopdKpeCvC3D2++FWEF0kPkwSwh8v3PgCW7dgAQYamA=";

const char* const sig1024_sha512 =
    "SfeAemFrmeeDBMHgbLDEuoYwcaPfTXwNaZ0bhQvs1uDwwfjN0dCsMh8E9tzSgeTR"
    "aMtiG0mxnxJyKP20pjwUA7hxSrdkt/7hh0kexggi7MPWYDgD6YfIF+HEHAUYgWRl"
    "wpiZuqt1qyvxsOfNfjAM2zIvZLoXEfpooC8e6gxhxPs=";

const char* const sig512_sha1 =
    "kuXzej/WAGAAFo5HptbnJnezKmXyLiReh0TAfyBCThPeOcRXlvjLyoRysokjX0hI"
    "lq5CedCkziKdnJMSlK7Mnw==";

const char* const sig512_sha256 =
    "l7FcjRCQ1eCszS0eRxWEqKbstPnNP2T2PCNytrK7WzS6UKqFeIiXxNumXPI927iH"
    "/XFKafXxCc1pKYjC4vZakw==";

} // namespace rsadata

#endif
