#include "PluginEditor.h"

#include <SoratoUI.h>

#include <cstring>

namespace sorato
{

namespace
{
    juce::String mimeFor (const juce::String& extension)
    {
        const auto e = extension.toLowerCase();

        if (e == "html" || e == "htm") return "text/html";
        if (e == "js" || e == "mjs")   return "text/javascript";
        if (e == "css")                return "text/css";
        if (e == "json" || e == "map") return "application/json";
        if (e == "svg")                return "image/svg+xml";
        if (e == "png")                return "image/png";
        if (e == "jpg" || e == "jpeg") return "image/jpeg";
        if (e == "ico")                return "image/vnd.microsoft.icon";
        if (e == "woff2")              return "font/woff2";
        if (e == "woff")               return "font/woff";
        if (e == "txt")                return "text/plain";
        return "application/octet-stream";
    }

    const juce::String& getDevUrl()
    {
        static const juce::String url = juce::SystemStats::getEnvironmentVariable ("SORATO_UI_DEV_URL", {});
        return url;
    }

    std::optional<juce::WebBrowserComponent::Resource> findEmbedded (const juce::String& fileName)
    {
        for (int i = 0; i < SoratoUI::namedResourceListSize; ++i)
        {
            const char* resourceName = SoratoUI::namedResourceList[i];
            const char* original = SoratoUI::getNamedResourceOriginalFilename (resourceName);

            if (original == nullptr || juce::String (original) != fileName)
                continue;

            int size = 0;
            const char* data = SoratoUI::getNamedResource (resourceName, size);

            if (data == nullptr || size <= 0)
                continue;

            std::vector<std::byte> bytes ((size_t) size);
            std::memcpy (bytes.data(), data, (size_t) size);

            return juce::WebBrowserComponent::Resource { std::move (bytes), mimeFor (fileName.fromLastOccurrenceOf (".", false, false)) };
        }

        return std::nullopt;
    }
}

bool SinglePageBrowser::pageAboutToLoad (const juce::String& newURL)
{
    return newURL == getResourceProviderRoot() || (devUrl.isNotEmpty() && newURL.startsWith (devUrl));
}

//==============================================================================

SoratoEditor::SoratoEditor (SoratoProcessor& p)
    : juce::AudioProcessorEditor (&p),
      processor (p),
      devUrl (getDevUrl()),
      web (juce::WebBrowserComponent::Options {}
#if JUCE_WINDOWS
               .withBackend (juce::WebBrowserComponent::Options::Backend::webview2)
               .withWinWebView2Options (juce::WebBrowserComponent::Options::WinWebView2 {}
                                            .withUserDataFolder (juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                                                     .getChildFile ("Sorato")
                                                                     .getChildFile ("WebView2"))
                                            .withStatusBarDisabled()
                                            .withBackgroundColour (juce::Colour (0xff0e0e0e)))
#endif
               .withNativeIntegrationEnabled()
               .withNativeFunction ("getState", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   done (processor.buildStateVar());
               })
               .withNativeFunction ("browse", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   browseForFile();
                   done (true);
               })
               .withNativeFunction ("loadDemo", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   processor.loadDemoLoop();
                   done (true);
               })
               .withNativeFunction ("loadDemoSong", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   processor.loadDemoSong();
                   done (true);
               })
               .withNativeFunction ("setSequence", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       processor.setSequence (args[0]);

                   done (true);
               })
               .withNativeFunction ("setSeqPlaying", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       processor.setSeqPlaying ((bool) args[0]);

                   done (true);
               })
               .withNativeFunction ("exportNow", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   done (processor.exportNow (args.size() >= 1 ? args[0] : juce::var()));
               })
               .withNativeFunction ("revealFolder", [] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       juce::File (args[0].toString()).revealToUser();

                   done (true);
               })
               .withNativeFunction ("setMono", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       processor.setMono ((bool) args[0]);

                   done (true);
               })
               .withNativeFunction ("setKeyShift", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       processor.setKeyShift ((int) args[0]);

                   done (true);
               })
               .withNativeFunction ("setSyncMode", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       processor.setSyncMode ((int) args[0]);

                   done (true);
               })
               .withNativeFunction ("setSampleBpm", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1)
                       processor.setSampleBpm ((double) args[0]);

                   done (true);
               })
               .withNativeFunction ("undo", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   processor.undo();
                   done (true);
               })
               .withNativeFunction ("redo", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   processor.redo();
                   done (true);
               })
               .withNativeFunction ("uploadChunk",[this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   // A file dropped on the window arrives from the page in base64 chunks (the web view gives no file path).
                   // It is rebuilt in Sorato's cache folder and then opened like any other file.
                   bool ok = false;

                   if (args.size() >= 4)
                   {
                       const auto name = juce::File::createLegalFileName (args[0].toString());
                       const int index = (int) args[1], total = (int) args[2];
                       const auto folder = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory)
                                               .getChildFile ("Sorato").getChildFile ("dropped");
                       folder.createDirectory();
                       const auto file = folder.getChildFile (name.isEmpty() ? juce::String ("dropped") : name);

                       if (index == 0)
                           file.deleteFile();

                       juce::MemoryOutputStream bytes;

                       if (juce::Base64::convertFromBase64 (bytes, args[3].toString()))
                       {
                           juce::FileOutputStream out (file);   // positioned at the end of an existing file

                           if (out.openedOk() && out.write (bytes.getData(), bytes.getDataSize()))
                           {
                               out.flush();
                               ok = true;

                               if (index == total - 1)
                                   processor.loadFile (file);
                           }
                       }
                   }

                   done (ok);
               })
               .withNativeFunction ("preview",[this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 2)
                       processor.previewRegion ((double) args[0], (double) args[1]);

                   done (true);
               })
               .withNativeFunction ("stopPreview", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   processor.stopPreview();
                   done (true);
               })
               .withNativeFunction ("pickRegion", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 2)
                       processor.pickRegion ((double) args[0], (double) args[1]);

                   done (true);
               })
               .withNativeFunction ("backToSong", [this] (const juce::Array<juce::var>&, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   processor.backToSong();
                   done (true);
               })
               .withNativeFunction ("triggerPad", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 2)
                       processor.triggerPad ((int) args[0], (bool) args[1], args.size() >= 3 ? (float) (double) args[2] : 1.0f);

                   done (true);
               })
               .withNativeFunction ("setPad", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 2)
                       processor.setPad ((int) args[0], args[1]);

                   done (true);
               })
               .withNativeFunction ("rechop", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 2)
                       processor.rechop ((int) args[0], (float) (double) args[1]);

                   done (true);
               })
               .withNativeFunction ("setChops", [this] (const juce::Array<juce::var>& args, juce::WebBrowserComponent::NativeFunctionCompletion done)
               {
                   if (args.size() >= 1 && args[0].isArray())
                   {
                       std::vector<double> starts;

                       for (const auto& v : *args[0].getArray())
                           starts.push_back ((double) v);

                       processor.setChopStarts (std::move (starts));
                   }

                   done (true);
               })
               .withResourceProvider ([this] (const juce::String& url) { return getResource (url); },
                                      devUrl.isNotEmpty() ? juce::URL (devUrl).getOrigin() : std::optional<juce::String> {}))
{
    web.devUrl = devUrl;
    addAndMakeVisible (web);

    setResizeLimits (960, 600, 2560, 1600);
    setResizable (true, true);
    setSize (1280, 800);

    processor.addChangeListener (this);

    if (devUrl.isNotEmpty())
        web.goToURL (devUrl);
    else
        web.goToURL (juce::WebBrowserComponent::getResourceProviderRoot());

    startTimerHz (30);
}

SoratoEditor::~SoratoEditor()
{
    stopTimer();
    processor.removeChangeListener (this);
}

void SoratoEditor::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0e0e0e));
}

void SoratoEditor::resized()
{
    web.setBounds (getLocalBounds());
}

std::optional<juce::WebBrowserComponent::Resource> SoratoEditor::getResource (const juce::String& url) const
{
    auto path = url == "/" ? juce::String ("index.html") : url.fromFirstOccurrenceOf ("/", false, false);
    path = path.upToFirstOccurrenceOf ("?", false, false);

    if (path.isEmpty())
        path = "index.html";

    if (auto r = findEmbedded (path))
        return r;

    // The real UI was not built into this binary (no npm at configure time): show a plain explanation instead.
    if (path == "index.html")
        return findEmbedded ("fallback.html");

    return std::nullopt;
}

void SoratoEditor::changeListenerCallback (juce::ChangeBroadcaster*)
{
    web.emitEventIfBrowserIsVisible ("state", processor.buildStateVar());
}

void SoratoEditor::timerCallback()
{
    auto& sampler = processor.getSampler();
    const auto mask = sampler.getPlayingMask();
    const auto playhead = sampler.getPlayhead();
    const int step = processor.isSequencerRunning() ? processor.getSequencer().getCurrentStep() : -1;
    const float hostBpm = (float) std::round (processor.getHostBpm() * 10.0) / 10.0f;

    if (mask == lastMask && playhead == lastPlayhead && step == lastStep && hostBpm == lastHostBpm)
        return;

    lastMask = mask;
    lastPlayhead = playhead;
    lastStep = step;
    lastHostBpm = hostBpm;

    auto* o = new juce::DynamicObject();
    o->setProperty ("mask", (int) mask);
    o->setProperty ("playhead", (double) playhead);
    o->setProperty ("step", step);
    o->setProperty ("hostBpm", (double) hostBpm);
    web.emitEventIfBrowserIsVisible ("meters", juce::var (o));
}

void SoratoEditor::browseForFile()
{
    chooser = std::make_unique<juce::FileChooser> ("Choose a sound", juce::File(), "*.wav;*.mp3;*.flac;*.aif;*.aiff;*.ogg");

    chooser->launchAsync (juce::FileBrowserComponent::openMode | juce::FileBrowserComponent::canSelectFiles,
                          [this] (const juce::FileChooser& fc)
                          {
                              const auto file = fc.getResult();

                              if (file != juce::File())
                                  processor.loadFile (file);
                          });
}

} // namespace sorato
