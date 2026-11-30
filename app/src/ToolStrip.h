// 트랜스포트 아래의 도구 줄: 자주 쓰는 명령을 아이콘과 이름의 단추로 둔다. 단추는 메뉴와 같은 명령을 부르고 그 상태(쓸 수 있음, 켜짐)를 따른다.
#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <memory>
#include <vector>

namespace daw
{

class ToolStrip final : public juce::Component, private juce::ApplicationCommandManagerListener
{
public:
    enum class Icon { newSong, open, save, exportAudio, undo, redo, addTrack, importAudio, marker, mixer, score, instrument, quantize, stepInput, monitor };

    explicit ToolStrip (juce::ApplicationCommandManager& commands);
    ~ToolStrip() override;

    // 단추 하나. group 이 앞 단추와 다르면 사이를 띄운다
    void add (juce::CommandID command, Icon icon, const juce::String& label, int group);
    void refresh();   // 명령의 상태를 다시 읽는다
    static constexpr int height = 36;

    void paint (juce::Graphics& g) override;
    void resized() override;

private:
    class Item;
    void applicationCommandInvoked (const juce::ApplicationCommandTarget::InvocationInfo&) override {}
    void applicationCommandListChanged() override { refresh(); }

    juce::ApplicationCommandManager& commands_;
    std::vector<std::unique_ptr<Item>> items_;
};

} // namespace daw
