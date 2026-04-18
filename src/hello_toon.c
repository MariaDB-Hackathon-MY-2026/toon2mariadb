#include <string.h>
#include <mariadb/mysql.h>

my_bool hello_toon_init(UDF_INIT *initid, UDF_ARGS *args, char *message) {
    return 0;
}

void hello_toon_deinit(UDF_INIT *initid) {}

char *hello_toon(UDF_INIT *initid, UDF_ARGS *args, char *result,
                 unsigned long *length, char *is_null, char *error) {
    const char *out = "TOON plugin is alive!";
    *length = strlen(out);
    memcpy(result, out, *length);
    return result;
}
