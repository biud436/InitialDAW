/**
 * macOS에서 컴퓨터 키보드 연주에 사용하는 키 입력을 JUCE의 키 처리보다 먼저 수신합니다.
 *
 * 키 입력은 NSEvent의 로컬 모니터로 수신합니다.
 * 키를 물리 위치(가상 키 코드)로 읽으므로 한글 입력기의 영향을 받지 않습니다.
 * 연주에 사용한 이벤트는 앱에 넘기지 않으므로 처리하지 않은 키의 경고음이 나지 않습니다.
 * ⌘, ⌃, ⌥와 함께 누른 키와 플러그인 화면이나 대화상자 같은 다른 창의 키 입력은 그대로 넘깁니다.
 */
#pragma once

#include <juce_gui_extra/juce_gui_extra.h>

#include <functional>

namespace daw
{

class NativeKeys final
{
public:
    /**
     * 키 이벤트를 처리하는 함수
     *
     * 인자는 글자, 누름 여부, 반복 여부입니다.
     * true를 반환하면 그 이벤트를 앱에 넘기지 않습니다.
     * owner의 창에 들어온 키 입력만 이 함수에 전달합니다.
     */
    using Handler = std::function<bool (int code, bool down, bool repeat)>;
    NativeKeys (juce::Component& owner, Handler handler);
    ~NativeKeys();

    /**
     * 이 운영체제에서 사용할 수 있는지 반환합니다.
     */
    static bool available();

private:
    juce::Component& owner_;
    Handler handler_;
    void* monitor_ = nullptr;
};

} // namespace daw
