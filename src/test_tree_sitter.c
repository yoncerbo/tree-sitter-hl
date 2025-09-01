
#include <stddef.h>
#include <stdint.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include <tree_sitter/api.h>

#include "common.h"
#include "string.c"
#include "fs.c"

const char *FILENAME = "example.c";

typedef union {
  struct RGBA { uint8_t r, g, b, a } rgba;
  uint32_t uint;
} Color;

#define RGB(r, g, b) ((Color){ .rgba = { (r), (g), (b), 255 }})
#define HEX(value) ((Color){ .uint = __builtin_bswap32(((value) << 8) | 255) })

typedef struct {
  Str name;
  Color color;
} Highlight;

// https://github.com/Abstract-IDE/Abstract-cs/blob/main/lua/abscs/themes/aqua.lua
const Highlight HIGHLIGHTS[] = {
  { STR("variable"),          HEX(0x00bfa4) },
  { STR("constant"),          HEX(0xffcc66) },
  { STR("keyword"),           HEX(0xe30022) },
  { STR("operator"),          HEX(0xf92672) },
  { STR("delimiter"),         HEX(0xcccccc) },
  { STR("string"),            HEX(0xcf5c36) },
  { STR("number"),            HEX(0xffcc66) },
  { STR("property"),          HEX(0x00cc99) },
  { STR("label"),             HEX(0x888888) },
  { STR("type"),              HEX(0x1d918b) },
  { STR("function"),          HEX(0xffffff) },
  { STR("function.special"),  HEX(0xffffff) },
  { STR("comment"),           HEX(0x5c4d4d) },
  { STR("punctuation"),       HEX(0xfffade) },
  { STR("character"),         HEX(0x50c16e) },
  { STR("boolean"),           HEX(0x01a0f5) },
};
const uint32_t HIGHLIGHTS_LEN = sizeof(HIGHLIGHTS) / sizeof(Highlight);

const TSLanguage *tree_sitter_c(void);

int main(void) {
  TSParser *parser = ts_parser_new();

  Str file = map_file_readonly(FILENAME);
  assert(file.ptr);

  ts_parser_set_language(parser, tree_sitter_c());

  TSTree *tree = ts_parser_parse_string(parser, NULL, file.ptr, file.len);
  TSNode root_node = ts_tree_root_node(tree);

  char *str = ts_node_string(root_node);
  printf("Syntax: %s\n", str);
  free(str);

  // https://github.com/nvim-treesitter/nvim-treesitter/blob/master/queries/c/highlights.scm
  Str highlight = map_file_readonly("highlight.scm");
  assert(highlight.ptr);

  // https://tree-sitter.github.io/tree-sitter/using-parsers/queries/4-api.html
  TSQueryError query_error = {};
  uint32_t query_offset = 0;
  TSQuery *query = ts_query_new(tree_sitter_c(), highlight.ptr, highlight.len, &query_offset, &query_error);
  if (query == NULL) {
    fprintf(stderr, "Query creation failed\n");
    DEBUGD(query_error);
    exit(1);
  }

#define MAX_CAPTURES 64
  Color captures[MAX_CAPTURES];
  uint32_t capture_count = ts_query_capture_count(query);
  assert(capture_count < MAX_CAPTURES);

  for (int i = 0; i < capture_count; ++i) {
    uint32_t len;
    const char *name = ts_query_capture_name_for_id(query, i, &len);
    Str query_name = { name, len };
    Color color = HEX(0xaaaaaa);

    while (1) {
      for (int j = 0; j < HIGHLIGHTS_LEN; ++j) {
        if (!str_eq(HIGHLIGHTS[j].name, query_name)) continue;
        color = HIGHLIGHTS[j].color;
        goto while_end;
      }

      while (1) {
        if (query_name.len == 1) goto while_end;
        query_name.len--;
        if (query_name.ptr[query_name.len] == '.') break;
      }
    }
while_end:

    captures[i] = color;
    printf("%.*s: 0x%x\n", len, name, __builtin_bswap32(color.uint) >> 8);
  }

  TSQueryCursor *cursor = ts_query_cursor_new();
  ts_query_cursor_exec(cursor, query, root_node);

  typedef struct {
    uint32_t start;
    uint16_t len;
    uint16_t hl;
  } Span;

#define MAX_SPANS 2048
  Span spans_arr[MAX_SPANS];
  uint16_t spans_len = 0;
  uint32_t last_end = 0;

  TSQueryMatch match;
  while (ts_query_cursor_next_match(cursor, &match)) {
    TSNode node = match.captures[0].node;
    uint32_t idx = match.captures[0].index;

    int start = ts_node_start_byte(node);
    int end = ts_node_end_byte(node);

    uint32_t len;
    const char *name = ts_query_capture_name_for_id(query, idx, &len);

    if (start < last_end) continue;
    printf("`%.*s`: %.*s:%d\n", end - start, &file.ptr[start], len, name, idx);

    last_end = end;

    assert(spans_len < MAX_SPANS);
    spans_arr[spans_len++] = (Span){
      .start = start,
      .len = end - start,
      .hl = match.captures[0].index,
    };
  }

  Color r = HEX(0xfffade);
  last_end = 0;
  for (int i = 0; i < spans_len; ++i) {
    Span sp = spans_arr[i];
    Color c = captures[sp.hl];
    printf("%.*s", sp.start - last_end, &file.ptr[last_end]);
    printf("\x1b[38;2;%d;%d;%dm", c.rgba.r, c.rgba.g, c.rgba.b);
    printf("%.*s" ANSI_RESET, sp.len, &file.ptr[sp.start]);
    printf("\x1b[38;2;%d;%d;%dm", r.rgba.r, r.rgba.g, r.rgba.b);
    last_end = sp.start + sp.len;
  }
  printf("%.*s", file.len - last_end, &file.ptr[last_end]);

  ts_tree_delete(tree);
  ts_parser_delete(parser);
  return 0;
}
