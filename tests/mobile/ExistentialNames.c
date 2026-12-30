// iOS 15's Swift gets the plain type for a protocol whose types are given, `any Clock<Duration>`: how much of its description is that.
#define ENCORE_IOS15
#include "../../shims/runtime/compat.c"
#include <stdio.h>

void *encore_get_contig_metadata(void) { return 0; }        // Swift code of the library, not asked for here

int main(void) {
    int bad = 0;
#define CHECK(text, want) do { size_t n = enc_shape_prefix(text); if (n != strlen(want) || memcmp(text, want, n)) { printf("%s: %.*s\n", text, (int)n, text); bad++; } } while (0)
    CHECK("s5Clock_ps8DurationV0B0RtzXP", "s5Clock_p");
    CHECK("4Main11my_protocol_px5ValueRtzXP", "4Main11my_protocol_p");
    CHECK("4Main1P_Xlx5ValueRtzXP", "4Main1P_Xl");
    CHECK("4Main1P_AA3BoxCXcx5ValueRtzXP", "4Main1P_AA3BoxCXc");
    CHECK("ypRi_s_Ri0_sXPXp", "yp");            // any (~Copyable & ~Escapable).Type
    CHECK("4Main3BoxC", "");
    struct { int32_t flags, text; } metatype = {2, 0}, plain = {0, 0};
    if (!enc_shape_is_metatype(&metatype, 1) || enc_shape_is_metatype(&plain, 1)) { printf("metatypes\n"); bad++; }
    printf(bad ? "FAILED %d\n" : "Names of protocols passed\n", bad);
    return bad != 0;
}
