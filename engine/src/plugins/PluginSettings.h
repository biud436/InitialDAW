/**
 * 플러그인에 적용할 설정입니다. 상태, 프로그램, 파라미터를 담습니다.
 *
 * 레지스트리 항목과 곡의 트랙이 함께 사용합니다.
 */
#pragma once

#include <juce_core/juce_core.h>

#include <map>
#include <optional>
#include <string>

namespace mr
{

struct PluginSettings
{
    /**
     * 파라미터 값
     *
     * 이름(또는 ID)에서 0..1 숫자나 파라미터의 표기 문자열("-12 dB")로 가는 표입니다.
     */
    std::map<std::string, juce::var> parameters;
    std::optional<int> program;
    juce::File stateFile;
    std::string stateBase64;

    bool empty() const noexcept { return parameters.empty() && ! program && stateFile == juce::File() && stateBase64.empty(); }
};

/**
 * 플러그인 상태를 표준 base64(RFC 4648) 문자열로 변환합니다.
 *
 * 생성 스크립트가 사용하는 Python base64 모듈과 결과가 같습니다.
 */
inline std::string encodePluginState (const juce::MemoryBlock& state)
{
    return juce::Base64::toBase64 (state.getData(), state.getSize()).toStdString();
}

inline bool decodePluginState (const std::string& text, juce::MemoryBlock& state)
{
    state.reset();
    juce::MemoryOutputStream out (state, false);
    const bool ok = juce::Base64::convertFromBase64 (out, juce::String::fromUTF8 (text.c_str()));
    out.flush();
    return ok;
}

} // namespace mr
