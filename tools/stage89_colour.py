"""Old and new full-view fingerprints for the two profiled mobile originals."""
PROFILES = {
    "e91e77a4533ed7cce551d83330676ea5c47dd5e55fb38adda7819366afdbdfc2":
        ("13068274834703846287", "16962259938827238775"),
    "cc3b7defc12c110c47f2a89bdfd2f4328f561fad7b8388a46ed19508f2edddd7":
        ("16322351676395651007", "17518263519403308598"),
}


def compare(sha, old, new):
    return (old, new) == PROFILES.get(sha, (old, old))
