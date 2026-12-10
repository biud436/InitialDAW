/**
 * 컴퓨터 키보드로 건반을 연주합니다.
 *
 * 아래 줄 Z X C V B N M , . /는 흰건반이고 그 위 줄 S D G H J L ;는 검은건반입니다.
 * Q W E R T Y U I O P [ ]는 한 옥타브 위의 흰건반이고 숫자 줄 2 3 5 6 7 9 0 =는 검은건반입니다.
 * Z와 Q는 한 옥타브 차이입니다.
 * 누르고 떼는 동작은 키의 상태로 읽어 화음과 동시 누르기를 처리합니다.
 * ⌘, ⌃, ⌥와 함께 누른 키는 단축키로 남깁니다.
 * 드럼 보기에서 줄을 지정하면 건반 대신 줄을 차례로 연주합니다.
 * 이때 Z X C V B N M , . /가 아래 열 줄이고 Q 줄, S 줄, 숫자 줄이 그 위로 이어집니다.
 * macOS에서는 NativeKeys가 키를 JUCE보다 먼저 물리 위치로 수신해 nativeKey로 넘깁니다.
 * 이 방식은 입력기와 상관없이 동작하고 경고음이 나지 않습니다.
 */
#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>
#include <map>
#include <set>
#include <vector>

namespace daw
{

class TypingKeyboard final : public juce::KeyListener
{
public:
    /**
     * Z 키가 놓일 수 있는 가장 낮은 C인 C1
     */
    static constexpr int lowestBase = 24;

    /**
     * Z 키가 놓일 수 있는 가장 높은 C인 C7
     */
    static constexpr int highestBase = 96;

    /**
     * 음이 울리기 시작하거나 그칠 때 호출하는 함수
     *
     * 같은 음을 두 키가 누르면 한 번만 호출합니다.
     */
    std::function<void (int pitch, bool on)> onNote;

    void setEnabled (bool enabled);
    bool isEnabled() const noexcept { return enabled_; }

    /**
     * Z 키의 음높이를 지정합니다.
     *
     * 음높이는 아래의 C로 내립니다.
     */
    void setBase (int pitch);
    int base() const noexcept { return base_; }

    /**
     * 낮은 줄부터 줄마다의 음높이를 지정합니다.
     *
     * 비우면 건반을 연주합니다.
     */
    void setRows (std::vector<int> pitches);
    bool hasRows() const noexcept { return ! rows_.empty(); }
    void releaseAll();

    /**
     * 운영체제가 먼저 수신한 키를 처리합니다.
     *
     * code는 물리 위치의 글자입니다.
     * 연주에 사용했으면 true를 반환하고 그 이벤트를 앱에 넘기지 않습니다.
     */
    bool nativeKey (int code, bool down, bool repeat);

    /**
     * 키의 상태를 읽는 방식을 지정합니다.
     *
     * 켜면 nativeKey가 수신한 상태로 키를 읽습니다.
     */
    void setNativeKeys (bool native) { native_ = native; }

    /**
     * macOS 가상 키 코드를 글자로 변환합니다.
     *
     * 연주에 사용하는 키만 변환하고 나머지는 0을 반환합니다.
     */
    static int asciiForVirtualKey (int virtualKey);

    /**
     * 키의 상태를 읽어 누르고 뗀 키를 알립니다.
     *
     * 변경된 키가 있으면 true를 반환합니다.
     * isDown을 지정하면 그 함수로 키의 상태를 읽습니다.
     * isDown은 테스트에서 사용합니다.
     */
    bool update (const std::function<bool (int keyCode)>& isDown = {});

    /**
     * 음높이마다 그 음을 내는 키의 글자를 반환합니다.
     */
    std::map<int, juce::String> labels() const;

    /**
     * 울리는 음의 목록을 반환합니다.
     */
    std::vector<int> held() const;

    /**
     * 키가 Z에서 몇 반음 떨어졌는지 반환합니다.
     *
     * 연주에 사용하지 않는 키는 -1을 반환합니다.
     */
    static int offsetOf (int keyCode);

    /**
     * 키의 줄 번호를 반환합니다.
     *
     * Z가 0입니다.
     * 연주에 사용하지 않는 키는 -1을 반환합니다.
     */
    static int rowOf (int keyCode);

    bool keyPressed (const juce::KeyPress& key, juce::Component* origin) override;
    bool keyStateChanged (bool isKeyDown, juce::Component* origin) override;

private:
    /**
     * 연주를 켰고 글 입력 칸에 포커스가 없는지 확인합니다.
     */
    bool listening() const;

    /**
     * 현재 그 키가 내는 음높이를 반환합니다.
     *
     * 없으면 -1을 반환합니다.
     */
    int pitchOf (int keyCode) const;

    bool enabled_ = true;
    bool native_ = false;
    int base_ = 60;
    std::vector<int> rows_;

    /**
     * nativeKey가 수신한 누른 키
     */
    std::set<int> pressed_;

    /**
     * 누른 키와 누를 때의 음높이
     *
     * 누른 채 옥타브를 변경해도 같은 음을 끄는 데 사용합니다.
     */
    std::map<int, int> down_;

    /**
     * 음높이와 그 음을 누르고 있는 키의 수
     */
    std::map<int, int> sounding_;
};

} // namespace daw
