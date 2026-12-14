#ifndef DA_H
#define DA_H

#include <limits.h>
#include <stdint.h>
#include <stdlib.h>

#define DA_DEFINE(Type, Name) \
    typedef struct { \
        Type* arr; \
        int size; \
        int capacity; \
    } Name; \
    \
    static inline int Name##_init(Name* array) { \
        array->arr = malloc(sizeof(Type)); \
        if (array->arr == NULL) return 1; \
        \
        array->size = 0; \
        array->capacity = 1; \
        return 0; \
    } \
    \
    static inline int Name##_append(Name* array, Type value) { \
        if (array->size >= array->capacity) { \
            if (array->capacity <= 0 || (size_t) array->capacity > INT_MAX / 2) return 1; \
            \
            int new_capacity = array->capacity * 2; \
            \
            if ((size_t) new_capacity > SIZE_MAX / sizeof(Type)) return 1; \
            \
            Type* temp = realloc(array->arr, sizeof(Type) * new_capacity); \
            if (temp == NULL) return 1; \
            \
            array->arr = temp; \
            array->capacity = new_capacity; \
        } \
        \
        array->arr[array->size] = value; \
        array->size++; \
        return 0; \
    } \
    \
    static inline int Name##_insert(Name* array, Type value, int idx) { \
        if (idx < 0 || idx > array->size) return 1; \
        \
        if (Name##_append(array, value)) return 1; \
        \
        for (int i = array->size - 2; i >= idx; i--) { \
            array->arr[i + 1] = array->arr[i]; \
        } \
        \
        array->arr[idx] = value; \
        return 0; \
    }

#endif
