def can_build(env, platform):
    if platform == "android" and env["target"] == "editor":
        return False
    return True


def configure(env):
    if env["platform"] == "web" and env["dlink_enabled"]:
        env.Append(LINKFLAGS=["-fwasm-exceptions"])


def is_enabled():
    return True


def get_doc_classes():
    return [
        "@Haxe",
        "HaxeLanguage",
        "HaxeScript",
        "HaxeSyntaxHighlighter",
    ]


def get_doc_path():
    return "doc_classes"
