/*
 * Copyright 2026 Nelson Somé
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENCE file in the project root for license information.
 */

#include <string.h>
#include "allocator.h"

static bool ar_allocator_desc_is_valid(const ARAllocatorDesc* desc)
{
    AR_ASSERT(desc);

    if(!desc)
        return false;

    bool has_alloc        = (desc->vtable.allocate != NULL);
    bool has_calloc       = (desc->vtable.zero_allocate != NULL);
    bool has_adv_realloc  = (desc->vtable.advanced_reallocate != NULL);
    bool has_free         = (desc->vtable.deallocate != NULL);
    bool has_clear        = (desc->vtable.clear != NULL);
    bool has_align_alloc  = (desc->vtable.align_allocate != NULL);
    bool has_align_calloc = (desc->vtable.align_zero_allocate != NULL);
    bool has_align_free   = (desc->vtable.align_deallocate != NULL);

    // if the allocator has no way to allocate then it is invalid:
    if(!has_alloc && !has_calloc && !has_align_alloc && !has_align_calloc)
        return false;

    // if the allocator is a normal allocator, it must have a way to free the memory
    // so free or clear must be present.
    if(has_alloc || has_calloc || has_adv_realloc)
    {
        if(!has_free && !has_clear)
            return false;
    }

    // if the allocator is advanced, it must have a way to free the aligned memory.
    if(has_align_alloc || has_align_calloc)
    {
        if(!has_align_free && !has_clear)
            return false;
    }

    return true;
}

static ARAllocatorCapabilityFlags ar_allocator_desc_get_capabilities(const ARAllocatorDesc* desc)
{
    if(!desc)
        return (ARAllocatorCapabilityFlags)0;

    ARAllocatorCapabilityFlags caps = 0;
    const ARAllocatorInterface* iface = &desc->vtable;

    if(iface->allocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ALLOCATE;
    if(iface->zero_allocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ZERO_ALLOCATE;
    if(iface->reallocate)
        caps |= AR_ALLOCATOR_CAPABILITY_REALLOCATE;
    if(iface->deallocate)
        caps |= AR_ALLOCATOR_CAPABILITY_DEALLOCATE;
    if(iface->clear)
        caps |= AR_ALLOCATOR_CAPABILITY_CLEAR;
    if(iface->align_allocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ALIGN_ALLOCATE;
    if(iface->align_zero_allocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ALIGN_ZERO_ALLOCATE;
    if(iface->align_reallocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ALIGN_REALLOCATE;
    if(iface->advanced_reallocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ADVANCED_REALLOCATE;
    if(iface->align_deallocate)
        caps |= AR_ALLOCATOR_CAPABILITY_ALIGN_DEALLOCATE;

    return caps;
}

ARResult ar_allocator_init(ARAllocator* out_allocator, const ARAllocatorDesc* desc)
{
    AR_ASSERT(out_allocator);
    AR_ASSERT(desc);

    if(!out_allocator)
        return ar_result_failure(AR_ERROR_INVALID_ARGUMENT);

    *out_allocator = (ARAllocator) {0};

    if(!ar_allocator_desc_is_valid(desc))
        return ar_result_failure(AR_ERROR_INVALID_DESCRIPTOR);

    ARAllocatorCapabilityFlags flags = ar_allocator_desc_get_capabilities(desc);

    ARAllocator allocator = {
        .context      = desc->context,
        .vtable       = desc->vtable,
        .capabilities = flags,
    };

    *out_allocator = allocator;

    return ar_result_success();
}

bool ar_allocator_is_valid(const ARAllocator* allocator)
{
    AR_ASSERT(allocator);

    if(!allocator)
        return false;

    bool has_alloc        = (allocator->vtable.allocate != NULL);
    bool has_calloc       = (allocator->vtable.zero_allocate != NULL);
    bool has_adv_realloc  = (allocator->vtable.advanced_reallocate != NULL);
    bool has_free         = (allocator->vtable.deallocate != NULL);
    bool has_clear        = (allocator->vtable.clear != NULL);
    bool has_align_alloc  = (allocator->vtable.align_allocate != NULL);
    bool has_align_calloc = (allocator->vtable.align_zero_allocate != NULL);
    bool has_align_free   = (allocator->vtable.align_deallocate != NULL);

    // if the allocator has no way to allocate then it is invalid:
    if(!has_alloc && !has_calloc && !has_align_alloc && !has_align_calloc)
        return false;

    // if the allocator is a normal allocator, it must have a way to free the memory
    // so free or clear must be present.
    if(has_alloc || has_calloc || has_adv_realloc)
    {
        if(!has_free && !has_clear)
            return false;
    }

    // if the allocator is advanced, it must have a way to free the aligned memory.
    if(has_align_alloc || has_align_calloc)
    {
        if(!has_align_free && !has_clear)
            return false;
    }

    return true;
}

bool ar_allocator_is_advanced(const ARAllocator* allocator)
{
    AR_ASSERT(allocator);

    bool has_align_alloc  = (allocator->vtable.align_allocate != NULL);
    bool has_align_calloc = (allocator->vtable.align_zero_allocate != NULL);
    bool has_align_free   = (allocator->vtable.align_deallocate != NULL);
    bool has_clear        = (allocator->vtable.clear != NULL);

    return ((has_align_alloc || has_align_calloc) && (has_align_free || has_clear));
}

bool ar_allocator_has_capabilities(const ARAllocator* allocator, ARAllocatorCapabilityFlags capabilities)
{
    AR_ASSERT(allocator);
    return (allocator->capabilities & capabilities) == capabilities;
}

void* ar_allocator_get_ctx(const ARAllocator* allocator)
{
    AR_ASSERT(allocator);
    return allocator->context;
}

ARResult ar_allocator_allocate(const ARAllocator* allocator, void** out_ptr, size_t size)
{
    AR_ASSERT(allocator && out_ptr);

    *out_ptr = NULL;
    if(size == 0)
        return ar_result_success();

    if(!allocator->vtable.allocate)
        return ar_result_failure(AR_ERROR_UNSUPPORTED_OPERATION);

    return allocator->vtable.allocate(allocator->context, out_ptr, size);
}

ARResult ar_allocator_allocate_array(const ARAllocator* allocator, void** out_ptr, size_t item_count, size_t item_size)
{
    AR_ASSERT(allocator && out_ptr);

    *out_ptr = NULL;
    if(item_count == 0 || item_size == 0)
        return ar_result_success();

    if(item_count > SIZE_MAX / item_size)
        return ar_result_failure(AR_ERROR_ALLOCATOR_SIZE_OVERFLOW);

    size_t alloc_size = item_count * item_size;

    if(allocator->vtable.zero_allocate)
        return ar_allocator_zero_allocate(allocator, out_ptr, alloc_size);

    if(!allocator->vtable.allocate)
        return ar_result_failure(AR_ERROR_UNSUPPORTED_OPERATION);

    ARResult result = allocator->vtable.allocate(allocator->context, out_ptr, alloc_size);
    memset(*out_ptr, 0, alloc_size);

    return result;
}

ARResult ar_allocator_zero_allocate(const ARAllocator* allocator, void** out_ptr, size_t size)
{
    AR_ASSERT(allocator && out_ptr);

    *out_ptr = NULL;
    if(size == 0)
        return ar_result_success();

    if(!allocator->vtable.zero_allocate)
        return ar_result_failure(AR_ERROR_UNSUPPORTED_OPERATION);

    return allocator->vtable.zero_allocate(allocator->context, out_ptr, size);
}

ARResult ar_allocator_reallocate(const ARAllocator* allocator, void** out_ptr, void* old_ptr, size_t new_size)
{
    AR_ASSERT(allocator && out_ptr);
    AR_ASSERT(old_ptr && new_size != 0);

    *out_ptr = NULL;

    if(!allocator->vtable.reallocate)
        return ar_result_failure(AR_ERROR_UNSUPPORTED_OPERATION);

    return allocator->vtable.reallocate(allocator->context, out_ptr, old_ptr, new_size);
}

ARResult ar_allocator_advanced_reallocate(const ARAllocator* allocator, void** out_ptr, void* old_ptr, size_t old_size, size_t new_size);

ARResult ar_allocator_align_allocate(const ARAllocator* allocator, void** out_ptr, size_t alignment, size_t size)
{
    AR_ASSERT(allocator && out_ptr);
    AR_ASSERT(alignment & (alignment - 1) == 0); // power of 2

    *out_ptr = NULL;
    if(size == 0)
        return ar_result_success();

    if(!allocator->vtable.align_allocate)
        return ar_result_failure(AR_ERROR_UNSUPPORTED_OPERATION);

    return allocator->vtable.align_allocate(allocator->context, out_ptr, alignment, size);
}

ARResult ar_allocator_align_zero_allocate(const ARAllocator* allocator, void** out_ptr, size_t alignment, size_t size);

ARResult ar_allocator_align_reallocate(const ARAllocator* allocator, void** out_ptr, void* old_ptr, size_t alignment, size_t new_size);

void ar_allocator_deallocate(const ARAllocator* allocator, void* ptr)
{
    AR_ASSERT(allocator);

    if(!ptr)
        return;

    if(!allocator->vtable.deallocate)
        return;

    allocator->vtable.deallocate(allocator->context, ptr);
}

void ar_allocator_safe_deallocate(const ARAllocator* allocator, void** ptr)
{
    AR_ASSERT(allocator && ptr);

    if(!*ptr)
        return;

    if(!allocator->vtable.deallocate)
        return;

    allocator->vtable.deallocate(allocator->context, *ptr);
    *ptr = NULL;
}

void ar_allocator_align_deallocate(const ARAllocator* allocator, void* ptr)
{
    AR_ASSERT(allocator);

    if(!ptr)
        return;

    if(!allocator->vtable.align_deallocate)
        return;

    allocator->vtable.align_deallocate(allocator->context, ptr);
}

void ar_allocator_clear(const ARAllocator* allocator)
{
    AR_ASSERT(allocator);

    if(!allocator->vtable.clear)
        return;

    allocator->vtable.clear(allocator->context);
}
