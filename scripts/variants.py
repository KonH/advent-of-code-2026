"""Canonical order and display labels for language / extra-variant implementations."""
ORDER = ["csharp", "csharp-jit", "cpp", "go", "rust", "python", "haskell", "go-fast"]
LABELS = {"csharp": "C# (AOT)", "csharp-jit": "C# (JIT)", "cpp": "C++", "go": "Go", "rust": "Rust", "python": "Python", "haskell": "Haskell", "go-fast": "Go (fast)"}


def ordered(keys):
    keys = list(keys)
    return [k for k in ORDER if k in keys] + sorted(k for k in keys if k not in ORDER)


def label(key):
    return LABELS.get(key, key)
