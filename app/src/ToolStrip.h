/**
 * 트랜스포트 아래의 도구 줄입니다.
 *
 * 자주 사용하는 명령을 아이콘과 이름이 있는 버튼으로 배치합니다.
 * 버튼은 메뉴와 같은 명령을 실행하고 그 명령의 상태를 따릅니다.
 * 명령의 상태는 사용 가능 여부와 켜짐 여부입니다.
 */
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

    /**
     * 버튼 하나를 추가합니다.
     *
     * group이 앞 버튼과 다르면 버튼 사이를 띄웁니다.
     */
    void add (juce::CommandID command, Icon icon, const juce::String& label, int group);

    /**
     * 명령의 상태를 다시 읽습니다.
     */
    void refresh();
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
