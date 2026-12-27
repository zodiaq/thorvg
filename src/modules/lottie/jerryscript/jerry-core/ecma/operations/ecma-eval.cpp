/* Copyright JS Foundation and other contributors, http://js.foundation
 *
 * Licensed under the Apache License, Version 2.0 (the "License");
 * you may not use this file except in compliance with the License.
 * You may obtain a copy of the License at
 *
 *     http://www.apache.org/licenses/LICENSE-2.0
 *
 * Unless required by applicable law or agreed to in writing, software
 * distributed under the License is distributed on an "AS IS" BASIS
 * WITHOUT WARRANTIES OR CONDITIONS OF ANY KIND, either express or implied.
 * See the License for the specific language governing permissions and
 * limitations under the License.
 */

#include "ecma-eval.h"

#include "ecma-builtins.h"
#include "ecma-exceptions.h"
#include "ecma-gc.h"
#include "ecma-globals.h"
#include "ecma-helpers.h"
#include "ecma-lex-env.h"

#include "jcontext.h"
#include "js-parser.h"
#include "lit-strings.h"
#include "vm.h"

/** \addtogroup ecma ECMA
 * @{
 *
 * \addtogroup eval eval
 * @{
 */

/**
 * Perform 'eval' with code stored in ecma-string
 *
 * See also:
 *          ecma_op_eval_chars_buffer
 *          ECMA-262 v5, 15.1.2.1 (steps 2 to 8)
 *
 * @return ecma value
 */
ecma_value_t
ecma_op_eval (ecma_value_t source_code, /**< source code */
              uint32_t parse_opts) /**< ecma_parse_opts_t option bits */
{
  JERRY_ASSERT (ecma_is_value_string (source_code));

  if (ecma_is_value_magic_string (source_code, LIT_MAGIC_STRING__EMPTY))
  {
    return ECMA_VALUE_UNDEFINED;
  }

  return ecma_op_eval_chars_buffer ((void *) &source_code, parse_opts | ECMA_PARSE_HAS_SOURCE_VALUE);
} /* ecma_op_eval */

/* Keep the source beside the entry. Lottie can release its copy before the context. */
struct ecma_eval_cache_entry_t
{
    ecma_eval_cache_entry_t* next_p;
    ecma_compiled_code_t* bytecode_p;
    size_t size;
};

static void
ecma_eval_cache_free(ecma_eval_cache_entry_t* entry_p)
{
    ecma_bytecode_deref(entry_p->bytecode_p);
    jmem_heap_free_block(entry_p, sizeof(*entry_p) + entry_p->size);
}

void ecma_eval_cache_clear(void)
{
    JERRY_DEFINE_CURRENT_CONTEXT();
    for (auto& head_p : JERRY_CONTEXT(eval_cache)) {
        while (head_p) {
            auto* entry_p = head_p;
            head_p = entry_p->next_p;
            ecma_eval_cache_free(entry_p);
        }
    }
}

/* Only host expressions use this path. Direct eval depends on the caller's scope. */
static ecma_compiled_code_t*
ecma_eval_compile(parser_source_char_t* source_p)
{
    JERRY_DEFINE_CURRENT_CONTEXT();
    /* Bound each chain independently so a long animation cannot evict the entire cache on every pass. */
    auto& cache = JERRY_CONTEXT(eval_cache);
    auto hash = lit_utf8_string_calc_hash(source_p->source_p, (lit_utf8_size_t)source_p->source_size);
    auto& head_p = cache[hash % (sizeof(cache) / sizeof(cache[0]))];
    auto** slot_p = &head_p;
    unsigned count = 0;
    while (auto* entry_p = *slot_p) {
        if (entry_p->size == source_p->source_size
            && memcmp(entry_p + 1, source_p->source_p, entry_p->size) == 0) {
            /* vm_run_eval consumes one reference, including on exceptions. */
            ecma_bytecode_ref(entry_p->bytecode_p);
            return entry_p->bytecode_p;
        }
        if (++count == 4) {
            *slot_p = NULL;
            ecma_eval_cache_free(entry_p);
            break;
        }
        slot_p = &entry_p->next_p;
    }

    auto* code_p = parser_parse_script(source_p, ECMA_PARSE_EVAL, NULL);
    if (code_p) {
        /* Allocation can flush the cache under memory pressure. */
        auto* entry_p = (ecma_eval_cache_entry_t*)jmem_heap_alloc_block_null_on_error(
            sizeof(ecma_eval_cache_entry_t) + source_p->source_size);
        if (entry_p) {
            memcpy(entry_p + 1, source_p->source_p, source_p->source_size);
            entry_p->size = source_p->source_size;
            entry_p->bytecode_p = code_p;
            ecma_bytecode_ref(code_p);
            entry_p->next_p = head_p;
            head_p = entry_p;
        }
    }
    return code_p;
}

/**
 * Perform 'eval' with code stored in continuous character buffer
 *
 * See also:
 *          ecma_op_eval
 *          ECMA-262 v5, 15.1.2.1 (steps 2 to 8)
 *
 * @return ecma value
 */
ecma_value_t
ecma_op_eval_chars_buffer (void *source_p, /**< source code */
                           uint32_t parse_opts) /**< ecma_parse_opts_t option bits */
{
  JERRY_DEFINE_CURRENT_CONTEXT ();
#if JERRY_PARSER
  JERRY_ASSERT (source_p != NULL);

  uint32_t is_strict_call = ECMA_PARSE_STRICT_MODE | ECMA_PARSE_DIRECT_EVAL;

  if ((parse_opts & is_strict_call) != is_strict_call)
  {
    parse_opts &= (uint32_t) ~ECMA_PARSE_STRICT_MODE;
  }

  parse_opts |= ECMA_PARSE_EVAL;

  ECMA_CLEAR_LOCAL_PARSE_OPTS ();

  auto* source = (parser_source_char_t*)source_p;
  /* Tagged templates require fresh template objects on each eval. */
  bool cacheable = parse_opts == ECMA_PARSE_EVAL && source->source_size
      && !memchr(source->source_p, '`', source->source_size);
  ecma_compiled_code_t* bytecode_p = cacheable ? ecma_eval_compile(source)
                                               : parser_parse_script(source_p, parse_opts, NULL);

  if (JERRY_UNLIKELY (bytecode_p == NULL))
  {
    return ECMA_VALUE_ERROR;
  }

  return vm_run_eval (bytecode_p, parse_opts);
#endif /* JERRY_PARSER */
} /* ecma_op_eval_chars_buffer */

/**
 * @}
 * @}
 */
