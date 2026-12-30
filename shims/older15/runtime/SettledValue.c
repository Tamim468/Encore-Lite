// The value of a SwiftUI attribute while the container around it is being updated (Ios15ToolbarBridge.swift).
//
// iOS 15 builds a toolbar's items when it builds the view, and the bridge has to read the content for that. Content with state of its own
// is a DynamicBody, which also asks for the phase of its container. While that container makes the view, its phase is not there yet: asking
// for it updates the container inside its own update, and AttributeGraph ends the app (Salt Player, issue 250). The phase around the
// container is there. So a body that waits for a phase gets that one for this one reading.
#include <dlfcn.h>
#include <stdint.h>
#include <string.h>

typedef struct { const uintptr_t *const *type; uint8_t *body; } AttributeInfo;
typedef struct { const void *value; _Bool changed; } Value;
static AttributeInfo (*infoOf)(uint32_t);
static uint8_t (*stateOf)(uint32_t);
enum { kDirty = 1 };

static const char *nameAt(const int32_t *field) { return *field ? (const char *)field + *field : ""; }

// The attributes that the rule behind an attribute reads, with their names: its fields of the type Attribute<...>.
typedef struct { const char *name; uint32_t *place; } Field;
static int fieldsOf(uint32_t attribute, Field *out, int room, const char **rule) {
    if (attribute & 3) return 0;                                        // not a node with a rule
    const AttributeInfo info = infoOf(attribute);
    const uintptr_t *metadata = info.type ? *info.type : NULL;
    if (!metadata || metadata[0] != 0x200 || !info.body) return 0;      // a struct
    const int32_t *descriptor = (const int32_t *)metadata[1];
    if ((descriptor[0] & 0x1f) != 17 || !descriptor[4]) return 0;
    *rule = nameAt(descriptor + 2);
    const int32_t *fields = descriptor + 4 + 0; fields = (const int32_t *)((const uint8_t *)fields + *fields);
    const uint32_t count = (uint32_t)descriptor[5], *offsets = (const uint32_t *)(metadata + descriptor[6]);
    if (!descriptor[6] || (uint32_t)fields[3] != count) return 0;
    int found = 0;
    for (uint32_t i = 0; i < count && found < room; i++) {
        const int32_t *record = fields + 4 + 3 * i;
        const uint8_t *type = (const uint8_t *)nameAt(record + 1);
        if (*type != 1 && *type != 2) continue;                         // begins with a type of another library
        int32_t distance; memcpy(&distance, type + 1, 4);
        const void *target = type + 1 + distance;
        if (*type == 2) target = *(const void *const *)target;
        if (!target || strcmp(nameAt((const int32_t *)target + 2), "Attribute")) continue;
        out[found++] = (Field){nameAt(record + 2), (uint32_t *)(info.body + offsets[i])};
    }
    return found;
}

// The nearest phase that is ready: a MergedPhase has the one around it first.
static uint32_t readyPhase(uint32_t phase) {
    for (int depth = 0; depth < 16; depth++) {
        if (!(phase & 3) && !(stateOf(phase) & kDirty)) return phase;
        Field fields[4]; const char *rule = "";
        if (fieldsOf(phase, fields, 4, &rule) < 1 || strcmp(rule, "MergedPhase")) return 0;
        phase = *fields[0].place;
    }
    return 0;
}

typedef struct { uint32_t *place, before; } Change;
static int settle(uint32_t attribute, Change *changes, int count, int room, int depth) {
    if (depth > 12 || (attribute & 3) || !(stateOf(attribute) & kDirty)) return count;
    Field fields[8]; const char *rule = "";
    const int n = fieldsOf(attribute, fields, 8, &rule);
    for (int i = 0; i < n; i++) {
        const uint32_t read = *fields[i].place;
        if (!strcmp(rule, "DynamicBody") && strstr(fields[i].name, "phase")) {
            const uint32_t ready = stateOf && !(read & 3) && (stateOf(read) & kDirty) ? readyPhase(read) : 0;
            if (ready && count < room) { changes[count++] = (Change){fields[i].place, read}; *fields[i].place = ready; }
        } else count = settle(read, changes, count, room, depth + 1);
    }
    return count;
}

__attribute__((visibility("hidden"))) const void *encore_settled_value(uint32_t attribute, const void *type) {
    static Value (*get)(uint32_t, uint32_t, const void *);
    if (!get) {
        infoOf = (AttributeInfo (*)(uint32_t))dlsym(RTLD_DEFAULT, "AGGraphGetAttributeInfo");
        stateOf = (uint8_t (*)(uint32_t))dlsym(RTLD_DEFAULT, "AGGraphGetValueState");
        get = (Value (*)(uint32_t, uint32_t, const void *))dlsym(RTLD_DEFAULT, "AGGraphGetValue");
    }
    Change changes[8]; int count = 0;
    if (infoOf && stateOf) count = settle(attribute, changes, 0, 8, 0);
    const void *value = get(attribute, 0, type).value;
    while (count--) *changes[count].place = changes[count].before;
    return value;
}
