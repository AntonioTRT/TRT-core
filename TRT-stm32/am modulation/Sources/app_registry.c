#include "app_registry.h"

const trt_app_t *app_find_by_id(uint16_t id)
{
    for (size_t i = 0; i < app_registry_count; ++i)
    {
        if (app_registry[i]->id == id)
        {
            return app_registry[i];
        }
    }
    return NULL;
}

const trt_app_t *app_find_by_hwid(uint8_t hwid, size_t *matches)
{
    const trt_app_t *first = NULL;
    size_t count = 0;
    for (size_t i = 0; i < app_registry_count; ++i)
    {
        if (app_registry[i]->hwid_family == hwid)
        {
            if (first == NULL)
            {
                first = app_registry[i];
            }
            ++count;
        }
    }
    if (matches != NULL)
    {
        *matches = count;
    }
    return first;
}
