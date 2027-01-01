"""melo.py - Teaches MkDocs the colors of Melo.

Part of the Melo project, under the MIT License.
SPDX-License-Identifier: MIT

Blocks marked `rust` get them, which is what GitHub knows and the tests compile,
and those marked `melo`, which nobody compiles."""

from pygments.lexer import RegexLexer, bygroups, include, words
from pygments.lexers._mapping import LEXERS
from pygments.token import (Comment, Keyword, Name, Number, Operator,
                            Punctuation, String, Whitespace)

__all__ = ["MeloLexer"]

KEYWORDS = """as break const continue dyn else enum extern fn for if impl in let
    loop macro match mod mut pub quote return static struct trait type unsafe use where
    while yield""".split()

NATIVE = """bool u8 u16 u32 u64 u128 usize i8 i16 i32 i64 i128 isize f16 f32 f64 f80
    f128 str never""".split()


class MeloLexer(RegexLexer):
    name = "Melo"
    aliases = ["melo", "rust"]
    filenames = ["*.me"]

    tokens = {
        "root": [
            (r"#!?\[", Name.Decorator, "attribute"),
            include("code"),
            (r"[][(){}]", Punctuation),
        ],
        "code": [
            (r"\s+", Whitespace),
            (r"//.*", Comment.Single),
            (r"/\*", Comment.Multiline, "comment"),
            (r'r(#*)"(.|\n)*?"\1', String),
            (r'"', String, "text"),
            (r"'(\\[^']+|[^'\\])'", String.Char),
            (r"'\w+", Name.Label),
            (r"0[xob][0-9a-fA-F_]+([iu](8|16|32|64|128|size))?", Number),
            (r"\d[\d_]*(\.\d[\d_]*)?([eE][+-]?\d+)?([iuf](8|16|32|64|80|128|size))?",
             Number),
            (r"(fn|macro)(\s+)(\w+)",
             bygroups(Keyword, Whitespace, Name.Function)),
            (r"(mod)(\s+)(\w+)",
             bygroups(Keyword, Whitespace, Name.Namespace)),
            (r"(yield)(\s+)(each)\b", bygroups(Keyword, Whitespace, Keyword)),
            (words(KEYWORDS, r"\b", r"\b"), Keyword),
            (words(NATIVE, r"\b", r"\b"), Keyword.Type),
            (r"(true|false|self|Self)\b", Keyword.Constant),
            (r"__\w+", Name.Builtin),
            (r"\w+!(?!=)", Name.Function.Magic),
            (r"\$\w*", Name.Variable),
            (r"[A-Z][A-Z0-9_]+\b", Name.Constant),
            (r"[A-Z]\w*", Name.Class),
            (r"[a-z_]\w*(?=::[^<])", Name.Namespace),
            (r"[a-z_]\w*(?=\(|::<)", Name.Function),
            # Fields, parameters, and what else gets a type or a value by name.
            (r"(\.)([a-z_]\w*\b)(?!\(|::<)", bygroups(Punctuation, Name.Property)),
            (r"[a-z_]\w*(?=\s*:(?!:))", Name.Property),
            (r"_\b", Keyword.Constant),
            (r"\.\.=?", Operator),
            (r"\w+", Name),
            (r"[-+*/%&|^!=<>?~@]+", Operator),
            (r"[.,;:]", Punctuation),
        ],
        "text": [
            (r'[^"\\]+', String),
            (r"\\(x[0-9a-fA-F]{2}|u\{\w+\}|.|\n)", String.Escape),
            (r'"', String, "#pop"),
        ],
        "comment": [
            (r"[^*/]+", Comment.Multiline),
            (r"/\*", Comment.Multiline, "#push"),
            (r"\*/", Comment.Multiline, "#pop"),
            (r"[*/]", Comment.Multiline),
        ],
        # The names of attributes stand out, and what is in them is code.
        "attribute": [
            (r"(\s*)(\w+)", bygroups(Whitespace, Name.Decorator), "values"),
            (r",", Punctuation),
            (r"\]", Name.Decorator, "#pop"),
        ],
        "values": [
            (r"[(\[]", Punctuation, "nested"),
            (r"(?=[],])", Whitespace, "#pop"),
            include("code"),
        ],
        "nested": [
            (r"[(\[{]", Punctuation, "#push"),
            (r"[])}]", Punctuation, "#pop"),
            include("code"),
        ],
    }


def on_config(config):
    """Put the lexer where Pygments looks for them. MkDocs calls this."""
    LEXERS.pop("RustLexer", None)
    LEXERS["MeloLexer"] = (__name__, MeloLexer.name, tuple(MeloLexer.aliases),
                          tuple(MeloLexer.filenames), ())

    return config
