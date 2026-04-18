#include <stdio.h>
#include <stdlib.h>
#include "../src/toon_parser.h"

void test(const char *label, const char *input) {
    printf("\n=== %s ===\n", label);
    printf("INPUT:\n%s\n", input);
    ToonValue *v = toon_parse(input);
    char *json = toon_to_json(v);
    printf("JSON: %s\n", json);
    free(json);
    toon_free(v);
}

int main() {
    test("Simple object",
        "name: Alice\n"
        "age: 30\n"
        "active: true\n");

    test("Null and numbers",
        "score: 9.5\n"
        "nickname: null\n"
        "winner: false\n");

    test("Nested object",
        "user:\n"
        "  name: Bob\n"
        "  age: 25\n");

    test("Tabular array",
        "users[2,]{id,name,role}:\n"
        "  1,Alice,admin\n"
        "  2,Bob,user\n");

    return 0;
}
