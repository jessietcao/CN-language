#pragma once

// ---------------------------------------------------------------
// The language's value types, shared between the semantic pass and
// later passes (codegen).
//
// Semantic analysis computes a Ty for every expression; storing it on
// the AST (Expr::ty) means codegen does not have to redo the typing. It
// reads each node's resolved type and, where an implicit 整数 -> 小数
// conversion is needed, emits it from the operand and target types
// alone — no explicit cast nodes in the tree.
//
//   Int    整数   (i64)
//   Double 小数
//   Char   字     (one Unicode codepoint)
//   String 字符串
//   Bool   是非
//   Void   空     (return type only)
//   Null   无     (the null value; assignable only where 字符串 is)
//   Error        placeholder after a type error, to stop cascades
// ---------------------------------------------------------------

enum class Ty { Int, Double, Char, String, Bool, Void, Null, Error };
