/*
 * Copyright 2026 Nelson Somé
 *
 * Licensed under the Apache License, Version 2.0.
 * See the LICENCE file in the project root for license information.
 */

/**
 * @file allocator.h
 * 
 * @author Nelson Somé
 * 
 * @brief Generic allocator interface.
 *
 * Wraps heap, pool, arena, and user-defined allocation strategies.
 * Every callback and memory-operation wrapper returns ARResult. Operations
 * producing a pointer write it through a caller-supplied output parameter.
 *
 * @note This file is part of AngryRocketCore.
 */

#ifndef AR_ALLOCATOR_H_
#define AR_ALLOCATOR_H_

#include <stdbool.h>
#include <stdint.h>
#include <stddef.h>
#include "attributes.h"
#include "errors.h"
#include "result.h"

/** Allocator error domain. */
#define AR_ERROR_DOMAIN_ALLOCATOR ((uint8_t)1U)

/** Packed allocator-domain error values. */
#define AR_ERROR_ALLOCATOR_OUT_OF_MEMORY     AR_ERROR_PACK(AR_ERROR_LAYER_PLATFORM, AR_ERROR_SOURCE_COMMON, AR_ERROR_DOMAIN_ALLOCATOR, AR_ERROR_SEVERITY_ERROR, 1U)
#define AR_ERROR_ALLOCATOR_INVALID_ALLOCATOR AR_ERROR_PACK(AR_ERROR_LAYER_PLATFORM, AR_ERROR_SOURCE_COMMON, AR_ERROR_DOMAIN_ALLOCATOR, AR_ERROR_SEVERITY_ERROR, 2U)
#define AR_ERROR_ALLOCATOR_INVALID_ALIGNMENT AR_ERROR_PACK(AR_ERROR_LAYER_PLATFORM, AR_ERROR_SOURCE_COMMON, AR_ERROR_DOMAIN_ALLOCATOR, AR_ERROR_SEVERITY_ERROR, 3U)
#define AR_ERROR_ALLOCATOR_SIZE_OVERFLOW     AR_ERROR_PACK(AR_ERROR_LAYER_PLATFORM, AR_ERROR_SOURCE_COMMON, AR_ERROR_DOMAIN_ALLOCATOR, AR_ERROR_SEVERITY_ERROR, 4U)

/** Optional allocator capabilities. Basic allocation is mandatory. */
#define AR_ALLOCATOR_CAPABILITY_ALLOCATE            (1U << 0U)
#define AR_ALLOCATOR_CAPABILITY_ZERO_ALLOCATE       (1U << 1U)
#define AR_ALLOCATOR_CAPABILITY_REALLOCATE          (1U << 2U)
#define AR_ALLOCATOR_CAPABILITY_ALIGN_ALLOCATE      (1U << 3U)
#define AR_ALLOCATOR_CAPABILITY_ALIGN_ZERO_ALLOCATE (1U << 4U)
#define AR_ALLOCATOR_CAPABILITY_ALIGN_REALLOCATE    (1U << 5U)
#define AR_ALLOCATOR_CAPABILITY_ADVANCED_REALLOCATE (1U << 6U)
#define AR_ALLOCATOR_CAPABILITY_DEALLOCATE          (1U << 7U)
#define AR_ALLOCATOR_CAPABILITY_ALIGN_DEALLOCATE    (1U << 8U)
#define AR_ALLOCATOR_CAPABILITY_SAFE_DEALLOCATE     (1U << 9U)
#define AR_ALLOCATOR_CAPABILITY_CLEAR               (1U << 10U)

AR_EXTERN_C_BEGIN

/* forward declaration */
typedef struct ARAllocatorDesc_t ARAllocatorDesc;
typedef struct ARAllocatorInterface_t ARAllocatorInterface;
typedef struct ARAllocator_t ARAllocator;

/** @brief Optional allocator capabilities flags. */
typedef uint32_t ARAllocatorCapabilityFlags;

/**
 * @brief Ordinary allocation callback.
 *
 * @param[in,out] context Allocator-specific context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] size Requested byte count.
 * @return Result describing success or failure.
 *
 * @post size == 0 is a successful no-op: *out_ptr == NULL, no allocation made.
 * @post For size > 0, success provides at least size bytes and a non-NULL
 *       pointer aligned to at least _Alignof(max_align_t).
 * @post On failure, *out_ptr is set to NULL.
 * @note Newly allocated bytes have unspecified contents. The allocation remains
 *       live until released according to the strategy's lifetime rules.
 * @attention An invalid out_ptr pointer is a programmer contract violation.
 */
typedef ARResult (*ARAllocFn)(void* context, void** out_ptr, size_t size);

/**
 * @brief Optional zero-initializing allocation callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] size Requested byte count.
 * @return Result describing success or failure.
 *
 * @post size == 0 is a successful no-op: *out_ptr == NULL, no allocation made.
 * @post For size > 0, success provides at least size bytes and a non-NULL
 *       pointer aligned to at least _Alignof(max_align_t), with all bytes
 *       initialized to zero.
 * @post On failure, *out_ptr is set to NULL.
 * @note The allocation's lifetime follows the strategy's ownership rules.
 * @attention An invalid out_ptr pointer is a programmer contract violation.
 */
typedef ARResult (*ARZeroAllocFn)(void* context, void** out_ptr, size_t size);

/**
 * @brief Optional reallocation callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] ptr Non-NULL live allocation belonging to this allocator.
 * @param[in] new_size New byte count, greater than zero.
 * @return Result describing success or failure.
 *
 * @attention ptr == NULL, new_size == 0, or out_ptr == NULL is a programmer
 *            contract violation. The pointer must be suitable for this
 *            callback and must not have been released or invalidated.
 * @post On success, *out_ptr is non-NULL, references at least new_size bytes,
 *       and meets _Alignof(max_align_t). The first min(old_size, new_size)
 *       bytes are preserved; newly added bytes are unspecified.
 * @post The allocation may move on success: if moved, ptr becomes invalid
 *       and the caller must use *out_ptr.
 * @post On failure, *out_ptr == NULL, and the original allocation remains live,
 *       unchanged, and caller-owned.
 */
typedef ARResult (*ARReallocFn)(void* context, void** out_ptr, void* ptr, size_t new_size);

/**
 * @brief Optional aligned allocation callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] alignment Required byte alignment; must be a non-zero power of two.
 * @param[in] size Requested byte count.
 * @return Result describing success or failure.
 *
 * @post size == 0 is a successful no-op: *out_ptr == NULL, no allocation made.
 * @post For size > 0, success provides at least size bytes and a non-NULL
 *       pointer aligned to at least alignment bytes.
 * @post On failure, *out_ptr is set to NULL.
 * @note Newly allocated bytes have unspecified contents. Allocations made with
 *       this callback must be released using the strategy's aligned release
 *       mechanism.
 * @attention An invalid out_ptr pointer or non-power-of-two alignment is a
 *            programmer contract violation.
 */
typedef ARResult (*ARAlignAllocFn)(void* context, void** out_ptr, size_t alignment, size_t size);

/**
 * @brief Optional zero-initializing aligned allocation callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] alignment Required byte alignment; must be a non-zero power of two.
 * @param[in] size Requested byte count.
 * @return Result describing success or failure.
 *
 * @post size == 0 is a successful no-op: *out_ptr == NULL, no allocation made.
 * @post For size > 0, success provides at least size bytes and a non-NULL
 *       pointer aligned to at least alignment bytes, with all bytes
 *       initialized to zero.
 * @post On failure, *out_ptr is set to NULL.
 * @note Allocations made with this callback must be released using the
 *       strategy's aligned release mechanism.
 * @attention An invalid out_ptr pointer or non-power-of-two alignment is a
 *            programmer contract violation.
 */
typedef ARResult (*ARAlignZeroAllocFn)(void* context, void** out_ptr, size_t alignment, size_t size);

/**
 * @brief Optional aligned reallocation callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] ptr Non-NULL live aligned allocation belonging to this allocator.
 * @param[in] alignment Required byte alignment; must be a non-zero power of two.
 * @param[in] new_size New byte count, greater than zero.
 * @return Result describing success or failure.
 *
 * @attention ptr == NULL, new_size == 0, out_ptr == NULL, or a non-power-of-two
 *            alignment is a programmer contract violation. The pointer must
 *            originate from an aligned allocation on this allocator and must not
 *            have been released or invalidated.
 * @post On success, *out_ptr is non-NULL, references at least new_size bytes,
 *       and is aligned to at least alignment bytes. The first
 *       min(old_size, new_size) bytes are preserved; newly added bytes are
 *       unspecified.
 * @post The allocation may move on success: if moved, ptr becomes invalid
 *       and the caller must use *out_ptr.
 * @post On failure, *out_ptr == NULL, and the original allocation remains live,
 *       unchanged, and caller-owned.
 */
typedef ARResult (*ARAlignReallocFn)(void* context, void** out_ptr, void* ptr, size_t alignment, size_t new_size);

/**
 * @brief Optional size-tracked reallocation callback.
 *
 * Intended for strategies (such as arenas, bump allocators, or slab
 * allocators) that do not store allocation headers internally and require
 * the caller to supply the previous allocation size.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[out] out_ptr Non-NULL writable pointer slot.
 * @param[in] old_ptr Live ordinary allocation belonging to this allocator, or NULL.
 * @param[in] old_size Byte size originally requested for old_ptr, or 0 if old_ptr is NULL.
 * @param[in] new_size New byte count.
 * @return Result describing success or failure.
 *
 * @attention out_ptr == NULL is a programmer contract violation.
 * @attention Mismatched nullity and size—specifically (old_ptr == NULL && old_size != 0)
 *            or (old_ptr != NULL && old_size == 0)—is a programmer contract violation.
 * @attention Passing a pointer obtained from align_allocate or align_zero_allocate
 *            results in undefined behavior.
 * @post If old_ptr == NULL and new_size == 0, succeeds as a no-op with *out_ptr == NULL.
 * @post If old_ptr == NULL and new_size > 0, behaves like allocate: on success,
 *       *out_ptr is non-NULL, references at least new_size bytes, and meets
 *       _Alignof(max_align_t).
 * @post If old_ptr != NULL and new_size == 0, releases old_ptr and succeeds with
 *       *out_ptr == NULL (old_ptr becomes invalid).
 * @post If old_ptr != NULL and new_size > 0, on success *out_ptr is non-NULL,
 *       references at least new_size bytes, and meets _Alignof(max_align_t). The
 *       first min(old_size, new_size) bytes are preserved; newly added bytes are
 *       unspecified.
 * @post Strategies may resize the allocation in place (for example, when old_ptr
 *       is the most recent allocation in an arena) or move it to a new block.
 *       If moved, old_ptr becomes invalid and the caller must use *out_ptr.
 * @post On failure, *out_ptr == NULL, and any existing old_ptr allocation remains
 *       live, unchanged, and caller-owned.
 */
typedef ARResult (*ARAdvancedReallocFn)(void* context, void** out_ptr, void* old_ptr, size_t old_size, size_t new_size);

/**
 * @brief Ordinary release callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[in] ptr Allocation pointer, or NULL.
 *
 * @post ptr == NULL is a safe no-op.
 * @post A non-NULL allocation is released and ptr becomes invalid.
 * @attention Non-NULL ptr must identify a live allocation compatible with
 *            this allocator's ordinary release operation.
 */
typedef void (*ARFreeFn)(void* context, void* ptr);

/**
 * @brief Optional aligned release callback.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[in] ptr Aligned allocation pointer, or NULL.
 *
 * @post ptr == NULL is a safe no-op.
 * @post A non-NULL aligned allocation is released and ptr becomes invalid.
 * @attention Non-NULL ptr must identify a live allocation created by this
 *            allocator's aligned allocation operation.
 */
typedef void (*ARAlignFreeFn)(void* context, void* ptr);

/**
 * @brief Optional safe release callback that nullifies the caller's pointer.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 * @param[in,out] ptr Address of the allocation pointer to release, or NULL.
 *
 * @post ptr == NULL or *ptr == NULL is a safe no-op.
 * @post When *ptr != NULL, the allocation is released and *ptr is set to NULL.
 * @attention If non-NULL, *ptr must identify a live allocation compatible with
 *            this allocator's ordinary release operation.
 */
typedef void (*ARSafeFreeFn)(void* context, void** ptr);

/**
 * @brief Optional bulk release/reset callback, useful for arena strategies.
 *
 * @param[in,out] context Strategy context; NULL handling is strategy-specific.
 *
 * @post Releases or resets all memory managed by the strategy. All previous
 *       allocation pointers obtained from this allocator become invalid.
 */
typedef void (*ARClearFn)(void* context);

/** @brief Function table supplied by a strategy. */
struct ARAllocatorInterface_t
{
    AR_PUBLIC ARAllocFn allocate;
    AR_PUBLIC ARZeroAllocFn zero_allocate;
    AR_PUBLIC ARReallocFn reallocate;
    AR_PUBLIC ARFreeFn deallocate;
    AR_PUBLIC ARClearFn clear;
    AR_PUBLIC ARAlignAllocFn align_allocate;
    AR_PUBLIC ARAlignZeroAllocFn align_zero_allocate;
    AR_PUBLIC ARAlignReallocFn align_reallocate;
    AR_PUBLIC ARAdvancedReallocFn advanced_reallocate;
    AR_PUBLIC ARAlignFreeFn align_deallocate;
    AR_PUBLIC ARSafeFreeFn safe_deallocate;
};

struct ARAllocatorDesc_t
{
    AR_PUBLIC AR_BORROWED void* context;
    AR_PUBLIC ARAllocatorInterface vtable;
};

/**
 * @brief Allocator wrapper and its discovered capabilities.
 *
 * A copied allocator references the same context and allocations; copying
 * does not transfer or duplicate any allocation's ownership.
 */
struct ARAllocator_t
{
    AR_PRIVATE AR_BORROWED void* context;
    AR_PRIVATE ARAllocatorInterface vtable;
};

AR_API ARResult ar_allocator_init(ARAllocator* out_allocator, const ARAllocatorDesc* desc);
AR_API bool ar_allocator_is_valid(const ARAllocator* allocator);
AR_API bool ar_allocator_is_advanced(const ARAllocator* allocator);
AR_API bool ar_allocator_has_capabilities(const ARAllocator* allocator, ARAllocatorCapabilityFlags capabilities);
AR_API void* ar_allocator_get_ctx(const ARAllocator* allocator);
AR_API ARResult ar_allocator_allocate(const ARAllocator* allocator, void** out_ptr, size_t size);
AR_API ARResult ar_allocator_allocate_array(const ARAllocator* allocator, void** out_ptr, size_t item_count, size_t item_size);
AR_API ARResult ar_allocator_zero_allocate(const ARAllocator* allocator, void** out_ptr, size_t size);
AR_API ARResult ar_allocator_reallocate(const ARAllocator* allocator, void** out_ptr, void* old_ptr, size_t new_size);
AR_API ARResult ar_allocator_advanced_reallocate(const ARAllocator* allocator, void** out_ptr, void* old_ptr, size_t old_size, size_t new_size);
AR_API ARResult ar_allocator_align_allocate(const ARAllocator* allocator, void** out_ptr, size_t alignment, size_t size);
AR_API ARResult ar_allocator_align_zero_allocate(const ARAllocator* allocator, void** out_ptr, size_t alignment, size_t size);
AR_API ARResult ar_allocator_align_reallocate(const ARAllocator* allocator, void** out_ptr, void* old_ptr, size_t alignment, size_t new_size);
AR_API void ar_allocator_deallocate(const ARAllocator* allocator, void* ptr);
AR_API void ar_allocator_safe_deallocate(const ARAllocator* allocator, void** ptr);
AR_API void ar_allocator_align_deallocate(const ARAllocator* allocator, void* ptr);
AR_API void ar_allocator_clear(const ARAllocator* allocator);

AR_EXTERN_C_END

#endif /* AR_ALLOCATOR_H_ */
