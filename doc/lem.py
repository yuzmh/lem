"""lem.py - Teaches MkDocs the colors of LEM.

Part of the LEM project, under the MIT License.
SPDX-License-Identifier: MIT

Blocks marked `lem` get them, and those marked `rust` too: that is what GitHub
knows, and what the tests compile."""

from pygments.lexer import RegexLexer, bygroups, words
from pygments.lexers._mapping import LEXERS
from pygments.token import (Comment, Keyword, Name, Number, Operator,
                            Punctuation, String, Whitespace)

__all__ = ["LemLexer"]

KEYWORDS = """as break const continue dyn else enum extern fn for gen if impl in let
    loop macro match mod mut pub quote return static struct trait type use where
    while yield""".split()

NATIVE = """bool u8 u16 u32 u64 u128 usize i8 i16 i32 i64 i128 isize f16 f32 f64 f80
    f128 str never range atomic""".split()


class LemLexer(RegexLexer):
    name = "LEM"
    aliases = ["lem", "rust"]
    filenames = ["*.em"]

    tokens = {
        "root": [
            (r"\s+", Whitespace),
            (r"//.*", Comment.Single),
            (r"/\*", Comment.Multiline, "comment"),
            (r"#!?\[", Name.Decorator, "attribute"),
            (r'r(#*)"(.|\n)*?"\1', String),
            (r'b?"(\\.|[^"\\])*"', String),
            (r"b?'(\\[^']+|[^'\\])'", String.Char),
            (r"'\w+", Name.Label),
            (r"0[xob][0-9a-fA-F_]+([iu](8|16|32|64|128|size))?", Number),
            (r"\d[\d_]*(\.\d[\d_]*)?([eE][+-]?\d+)?([iuf](8|16|32|64|80|128|size))?",
             Number),
            (r"(fn|macro)(\s+)(\w+)",
             bygroups(Keyword, Whitespace, Name.Function)),
            (words(KEYWORDS, r"\b", r"\b"), Keyword),
            (words(NATIVE, r"\b", r"\b"), Keyword.Type),
            (r"(true|false|self|Self)\b", Keyword.Constant),
            (r"\w+!(?!=)", Name.Function.Magic),
            (r"\$\w*", Name.Variable),
            (r"[A-Z][A-Z0-9_]+\b", Name.Constant),
            (r"[A-Z]\w*", Name.Class),
            (r"[a-z_]\w*(?=\(|::<)", Name.Function),
            (r"\w+", Name),
            (r"[-+*/%&|^!=<>?~@]+", Operator),
            (r"[][(){}.,;:]", Punctuation),
        ],
        "comment": [
            (r"[^*/]+", Comment.Multiline),
            (r"/\*", Comment.Multiline, "#push"),
            (r"\*/", Comment.Multiline, "#pop"),
            (r"[*/]", Comment.Multiline),
        ],
        # Brackets inside an attribute belong to it.
        "attribute": [
            (r'"(\\.|[^"\\])*"', String),
            (r"\[", Name.Decorator, "#push"),
            (r"\]", Name.Decorator, "#pop"),
            (r'[^]["]+', Name.Decorator),
        ],
    }


def on_config(config):
    """Put the lexer where Pygments looks for them. MkDocs calls this."""
    LEXERS.pop("RustLexer", None)
    LEXERS["LemLexer"] = (__name__, LemLexer.name, tuple(LemLexer.aliases),
                          tuple(LemLexer.filenames), ())

    return config
