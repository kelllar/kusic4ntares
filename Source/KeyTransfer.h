#pragma once

#include <JuceHeader.h>

/** Key transfer between Kusic Auto-Tune Suite plug-in instances.

    VST3 and AU give an effect no supported way to reach another instance's
    memory, and instances may live in different processes. The reliable,
    host-agnostic transport is therefore a small file in Application Support
    that KeyFinder writes and every Pitch Correction instance polls on the
    message thread.

    Safety properties:
      * no cross-instance pointers, so a closed instance cannot dangle
      * every write carries a monotonically increasing sequence number, so
        repeated sends are idempotent
      * each receiver writes an acknowledgement file, so the sender can report
        how many instances actually applied the transfer
*/
namespace k4::keytransfer
{

inline juce::File directory()
{
    auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory);
   #if JUCE_MAC
    root = root.getChildFile ("Application Support");
   #endif
    // Legacy path, shared by the tuner and KeyFinder: both reads and writes
    // use it, so an existing installed pair keeps talking across the rename.
    return root.getChildFile ("REA Tech");
}

inline juce::File transferFile() { return directory().getChildFile ("keytransfer.txt"); }
inline juce::File ackDirectory() { return directory().getChildFile ("acks"); }

inline juce::String newInstanceId()
{
    return juce::String::toHexString (juce::Random::getSystemRandom().nextInt64());
}

struct Message
{
    juce::int64 seq = 0;
    int  key = 9;          // 0 = C
    int  scale = 2;        // k4::scales::Id
    float referenceHz = 440.0f;
    juce::String target = "all";
};

inline bool write (const Message& m)
{
    directory().createDirectory();

    const juce::String text =
        "seq=" + juce::String (m.seq) + "\n"
        "key=" + juce::String (m.key) + "\n"
        "scale=" + juce::String (m.scale) + "\n"
        "ref=" + juce::String (m.referenceHz, 2) + "\n"
        "target=" + m.target + "\n";

    // Write to a temporary file and rename, so a reader never sees half a file.
    const auto tmp = transferFile().getSiblingFile ("keytransfer.tmp");
    if (! tmp.replaceWithText (text))
        return false;
    return tmp.moveFileTo (transferFile());
}

inline bool read (Message& m)
{
    const auto file = transferFile();
    if (! file.existsAsFile())
        return false;

    const auto text = file.loadFileAsString();
    if (text.isEmpty())
        return false;

    for (const auto& line : juce::StringArray::fromLines (text))
    {
        const auto kv = juce::StringArray::fromTokens (line, "=", "");
        if (kv.size() < 2) continue;

        const auto k = kv[0].trim();
        const auto v = kv[1].trim();

        if (k == "seq")         m.seq = v.getLargeIntValue();
        else if (k == "key")    m.key = juce::jlimit (0, 11, v.getIntValue());
        else if (k == "scale")  m.scale = v.getIntValue();
        else if (k == "ref")    m.referenceHz = juce::jlimit (400.0f, 480.0f, v.getFloatValue());
        else if (k == "target") m.target = v;
    }

    return m.seq > 0;
}

inline void acknowledge (const juce::String& instanceId, juce::int64 seq)
{
    ackDirectory().createDirectory();
    ackDirectory().getChildFile (instanceId + ".txt")
        .replaceWithText (juce::String (seq));
}

/** How many instances acknowledged this exact sequence number. */
inline int countAcknowledgements (juce::int64 seq)
{
    const auto dir = ackDirectory();
    if (! dir.isDirectory())
        return 0;

    int count = 0;
    for (const auto& entry : juce::RangedDirectoryIterator (dir, false, "*.txt"))
    {
        const auto value = entry.getFile().loadFileAsString().trim();
        if (value.getLargeIntValue() == seq)
            ++count;
    }
    return count;
}

/** Removes acknowledgements older than the current sequence. */
inline void pruneAcknowledgements (juce::int64 seq)
{
    const auto dir = ackDirectory();
    if (! dir.isDirectory())
        return;

    for (const auto& entry : juce::RangedDirectoryIterator (dir, false, "*.txt"))
    {
        const auto value = entry.getFile().loadFileAsString().trim();
        if (value.getLargeIntValue() < seq)
            entry.getFile().deleteFile();
    }
}

} // namespace k4::keytransfer
