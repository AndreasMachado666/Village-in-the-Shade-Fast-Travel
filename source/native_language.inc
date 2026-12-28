/* Native language policy is independent of the translation catalog.
 * Locale 1 is verified for game 1.3.3; unknown/read-error values fail closed.
 * Adding translations alone must not enable new burial or whistle travel.
 */
enum { NATIVE_LANGUAGE_ENGLISH = 1 };

static int english_ui(void)
{
    I language = 0;
    return rd(base + RVA_Language, &language, sizeof language) &&
           language == NATIVE_LANGUAGE_ENGLISH;
}

/* The generic Lua popup wrapper receives already localized message bytes.
 * Its constructor and yes/no callbacks do not uniquely identify the dog.
 * Preserve the verified English signature until the originating script or
 * message-resource identity can be established and tested.
 */
static int native_whistle_dialogue(U text)
{
    /* Caller must check english_ui() before matching the native text. */
    return exact_text(text, "Return home?");
}

/* This is a match against native item text, not a translation of mod text. */
static const char *native_bone_help_marker(void)
{
    return "so gigantic";
}
