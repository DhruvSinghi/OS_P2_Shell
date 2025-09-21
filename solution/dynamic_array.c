#include "dynamic_array.h"
/** 
* TODO: Implement all the methods with declarations in dynamic_array.h here, before proceeding with your project
*/
DynamicArray* da_create(size_t init_capacity)
{
    DynamicArray *dt = malloc(sizeof(DynamicArray));
    if (!dt)
    {
        perror("malloc");
        exit(-1);
    }
    dt->size = 0;
    dt->capacity = init_capacity;
    dt->data = malloc(sizeof(char*) * init_capacity);

    return dt;
}

void da_put(DynamicArray *da, const char* val)
{
    if(da->size + 1 >= da->capacity)
    {
        da->data = realloc(da->data, sizeof(char*) * (da->capacity + 5));
        da->capacity = da->capacity + 5;
    }
    da->data[da->size] = strdup(val);
    da->size = da->size + 1;
}

char *da_get(DynamicArray *da, const size_t ind)
{
    if(ind >= da->size)
        return NULL;
    else
    {
        return da->data[ind];
    }
}

void da_delete(DynamicArray *da, const size_t ind)
{
    if(ind < da->size)
    {
        free(da->data[ind]);
        for(unsigned int i = ind; i < da->size - 1; i++)
        {
            da->data[i] = da->data[i+1];
        }
        da->size = da->size - 1;
    }
    
}

void da_print(DynamicArray *da)
{
    for(unsigned int i = 0; i < da->size; i++)
    {
        printf("%s",da->data[i]);
    }
}

void da_free(DynamicArray *da)
{
    for(unsigned int i = 0; i < da->size; i++)
    {
        free(da->data[i]);
    }
    free(da->data);
    free(da);
}