#pragma once
#include <juce_gui_basics/juce_gui_basics.h>
#include <atomic>
#include <map>

// English / Korean interface text. English is the key: Lang::t ("Cutoff") gives the text to show.
// Parameter ids, option texts and preset names stay English inside the plugin (hosts, presets and Claude use them);
// only what is drawn is translated. This file is UTF-8 (CMakeLists.txt passes /utf-8 to MSVC).
namespace Lang
{
inline std::atomic<int>& state()      { static std::atomic<int> s { 0 }; return s; }          // 0 English, 1 Korean
inline std::atomic<int>& generation() { static std::atomic<int> g { 1 }; return g; }          // open editors watch this
inline bool korean()                  { return state().load() == 1; }
inline float textScale()              { return korean() ? 1.15f : 1.0f; }     // Hangul looks small next to Latin at the same size

inline const std::map<juce::String, juce::String>& dictionary()
{
    static const std::map<juce::String, juce::String> d = []
    {
        static const char* const pairs[][2] = {
            // ---- header, tabs, buttons
            { "Save", "저장" }, { "Cancel", "취소" }, { "Favs", "즐겨찾기" }, { "Dice", "랜덤" }, { "Mutate", "변형" },
            { "Tempo", "템포" }, { "Host tempo", "호스트 템포" }, { "ASK CLAUDE", "클로드에게" },
            { "New sound", "새 소리" }, { "Suggest a change", "변화 제안받기" }, { "Undo", "되돌리기" }, { "Key...", "키..." },
            { "Paste reply", "답변 붙여넣기" },
            { "SOUND", "사운드" }, { "MOD", "모듈레이션" }, { "FX", "이펙트" }, { "ARP / SEQ", "아르페지오 / 시퀀서" },
            { "Factory", "기본 프리셋" }, { "User", "사용자 프리셋" },
            { "Describe a sound and press New sound. Then ask for a change (\"darker, with a slower attack\") and press Suggest a change",
              "소리를 설명하고 '새 소리'를 누르세요. 그다음 바꾸고 싶은 점(\"더 어둡고 천천히 시작하게\")을 쓰고 '변화 제안받기'를 누르세요" },
            { "PITCH", "피치" }, { "WHEEL", "모듈" },
            // ---- group titles
            { "OSCILLATOR #", "오실레이터 #" }, { "LFO #", "LFO #" }, { "MIXER", "믹서" }, { "FILTER #", "필터 #" },
            { "AMP ENVELOPE", "앰프 엔벨로프" }, { "MOD ENVELOPE", "모듈레이션 엔벨로프" }, { "UNISON", "유니즌" }, { "VOICE", "보이스" },
            { "MOD MATRIX", "모듈레이션 매트릭스" }, { "ENVELOPE #", "엔벨로프 #" }, { "WHEELS AND MPE", "휠과 MPE" },
            { "EFFECTS CHAIN", "이펙트 체인" }, { "DISTORTION", "디스토션" }, { "CHORUS", "코러스" }, { "PHASER", "페이저" }, { "EQ", "EQ" },
            { "DELAY", "딜레이" }, { "REVERB", "리버브" }, { "OUTPUT", "출력" }, { "ARPEGGIATOR", "아르페지에이터" }, { "STEP SEQUENCER", "스텝 시퀀서" },
            // ---- control labels
            { "Source", "소스" }, { "Shape", "파형" }, { "Position", "위치" }, { "Root Note", "기준음" }, { "Phase", "위상" }, { "Octave", "옥타브" },
            { "Detune", "디튠" }, { "Level", "레벨" }, { "Type", "종류" }, { "Cutoff", "컷오프" }, { "Resonance", "레조넌스" }, { "Key Track", "키 트래킹" },
            { "Route A", "대상 A" }, { "Route B", "대상 B" }, { "Sync", "싱크" }, { "Rate", "속도" }, { "Amount A", "양 A" }, { "Amount B", "양 B" },
            { "Attack", "어택" }, { "Decay", "디케이" }, { "Sustain", "서스테인" }, { "Release", "릴리스" }, { "Target", "대상" }, { "Amount", "양" },
            { "Noise Type", "노이즈 종류" }, { "Noise", "노이즈" }, { "Osc Mix", "오실 믹스" }, { "Gain", "음량" }, { "Voices", "보이스 수" },
            { "Spread", "퍼짐" }, { "Mode", "모드" }, { "Glide", "글라이드" }, { "Master Tune", "전체 튜닝" }, { "Mod Wheel Target", "모듈 휠 대상" },
            { "Mod Wheel Amt", "모듈 휠 양" }, { "Bend Range", "벤드 범위" }, { "MPE Range", "MPE 범위" }, { "MPE", "MPE" }, { "Drive", "드라이브" },
            { "Mix", "믹스" }, { "Depth", "깊이" }, { "Feedback", "피드백" }, { "Low", "저음" }, { "Mid", "중음" }, { "Mid Freq", "중음 주파수" },
            { "High", "고음" }, { "Time", "시간" }, { "Size", "크기" }, { "Damping", "댐핑" }, { "Gate", "게이트" }, { "Octaves", "옥타브" },
            { "Swing", "스윙" }, { "Seq Length", "시퀀스 길이" }, { "Latch", "래치" }, { "Load...", "불러오기..." },
            // ---- parameter names (lesson bubbles)
            { "Osc# Source", "오실레이터 # 소스" }, { "Osc# Position", "오실레이터 # 위치" }, { "Osc# Root Note", "오실레이터 # 기준음" },
            { "Osc# Octave", "오실레이터 # 옥타브" }, { "Osc# Detune", "오실레이터 # 디튠" }, { "Osc# Phase", "오실레이터 # 위상" },
            { "Noise Level", "노이즈 레벨" }, { "LFO Shape", "LFO 파형" }, { "LFO Rate", "LFO 속도" }, { "LFO Sync", "LFO 싱크" },
            { "LFO Route A", "LFO 대상 A" }, { "LFO Route B", "LFO 대상 B" }, { "LFO Amount A", "LFO 양 A" }, { "LFO Amount B", "LFO 양 B" },
            { "Mod Attack", "모듈레이션 어택" }, { "Mod Decay", "모듈레이션 디케이" }, { "Mod Sustain", "모듈레이션 서스테인" }, { "Mod Release", "모듈레이션 릴리스" },
            { "Mod Env Target", "모듈레이션 엔벨로프 대상" }, { "Mod Env Amount", "모듈레이션 엔벨로프 양" }, { "Mod Wheel Amount", "모듈 휠 양" },
            { "Dist Type", "디스토션 종류" }, { "Dist Drive", "디스토션 드라이브" }, { "Dist Mix", "디스토션 믹스" },
            { "Delay Sync", "딜레이 싱크" }, { "Delay Time", "딜레이 시간" }, { "Delay Feedback", "딜레이 피드백" }, { "Delay Mix", "딜레이 믹스" },
            { "Reverb Size", "리버브 크기" }, { "Reverb Damping", "리버브 댐핑" }, { "Reverb Mix", "리버브 믹스" },
            { "Unison Voices", "유니즌 보이스 수" }, { "Unison Detune", "유니즌 디튠" }, { "Unison Spread", "유니즌 퍼짐" }, { "Voice Mode", "보이스 모드" },
            { "Filter Type", "필터 종류" }, { "Filter Key Track", "필터 키 트래킹" }, { "Filter # Type", "필터 # 종류" },
            { "Filter # Cutoff", "필터 # 컷오프" }, { "Filter # Resonance", "필터 # 레조넌스" },
            { "LFO # Shape", "LFO # 파형" }, { "LFO # Rate", "LFO # 속도" }, { "LFO # Sync", "LFO # 싱크" },
            { "Env # Attack", "엔벨로프 # 어택" }, { "Env # Decay", "엔벨로프 # 디케이" }, { "Env # Sustain", "엔벨로프 # 서스테인" }, { "Env # Release", "엔벨로프 # 릴리스" },
            { "Matrix # Source", "매트릭스 # 소스" }, { "Matrix # Target", "매트릭스 # 대상" }, { "Matrix # Amount", "매트릭스 # 양" },
            { "Arp Mode", "아르페지오 모드" }, { "Arp Rate", "아르페지오 속도" }, { "Arp Gate", "아르페지오 게이트" }, { "Arp Octaves", "아르페지오 옥타브" },
            { "Arp Swing", "아르페지오 스윙" }, { "Arp Latch", "아르페지오 래치" }, { "Seq Step # On", "시퀀서 #번 스텝 켜기" }, { "Seq Step # Pitch", "시퀀서 #번 스텝 음높이" },
            { "Chorus Rate", "코러스 속도" }, { "Chorus Depth", "코러스 깊이" }, { "Chorus Mix", "코러스 믹스" },
            { "Phaser Rate", "페이저 속도" }, { "Phaser Depth", "페이저 깊이" }, { "Phaser Feedback", "페이저 피드백" }, { "Phaser Mix", "페이저 믹스" },
            { "EQ Low", "EQ 저음" }, { "EQ Mid", "EQ 중음" }, { "EQ Mid Freq", "EQ 중음 주파수" }, { "EQ High", "EQ 고음" },
            { "Distortion On", "디스토션 켜기" }, { "Chorus On", "코러스 켜기" }, { "Phaser On", "페이저 켜기" }, { "EQ On", "EQ 켜기" },
            { "Delay On", "딜레이 켜기" }, { "Reverb On", "리버브 켜기" },
            // ---- options
            { "Off", "끔" }, { "On", "켬" }, { "None", "없음" }, { "Sine", "사인파" }, { "Saw", "톱니파" }, { "Square", "사각파" }, { "Triangle", "삼각파" },
            { "Wavetable", "웨이브테이블" }, { "Sample", "샘플" }, { "Sample (loop)", "샘플 (반복)" }, { "One-shot", "원샷" }, { "Sample (one-shot)", "샘플 (원샷)" },
            { "WT Saw Sweep", "WT 톱니 스윕" }, { "WT Resonant Peak", "WT 공명 피크" }, { "WT Pulse Width", "WT 펄스 폭" }, { "WT Square-Saw", "WT 사각-톱니" },
            { "WT Vowels", "WT 모음" }, { "WT Organ", "WT 오르간" }, { "WT Reed", "WT 리드" }, { "WT Glass Bell", "WT 유리 종" },
            { "WT FM Electric", "WT FM 일렉트릭" }, { "WT FM Metal", "WT FM 메탈" }, { "WT Hard Sync", "WT 하드 싱크" }, { "WT Wavefold", "WT 웨이브폴드" },
            { "WT Digital Grit", "WT 디지털 거침" }, { "WT Moving Partial", "WT 움직이는 배음" }, { "WT Comb", "WT 콤" }, { "WT Crushed", "WT 크러시" },
            { "Saw Up", "상승 톱니" }, { "Saw Down", "하강 톱니" }, { "Random", "무작위" }, { "Custom", "사용자 파형" },
            { "Osc# Pitch", "오실# 음높이" }, { "Osc# WT Pos", "오실# WT 위치" }, { "Osc# Level", "오실# 레벨" }, { "Amp", "앰프" },
            { "Filter# Cutoff", "필터# 컷오프" }, { "Pitch (all)", "음높이 (전체)" }, { "Pan", "좌우 위치" }, { "LFO Depth", "LFO 깊이" },
            { "Mod Env", "모듈 엔벨로프" }, { "Env #", "엔벨로프 #" }, { "Velocity", "건반 세기" }, { "Key", "건반 음높이" }, { "Mod Wheel", "모듈 휠" },
            { "Aftertouch", "애프터터치" }, { "Slide", "슬라이드" }, { "White", "화이트" }, { "Pink", "핑크" }, { "Brown", "브라운" },
            { "LP #", "로우패스 #" }, { "HP #", "하이패스 #" }, { "BP", "밴드패스" }, { "Notch", "노치" },
            { "Poly", "폴리" }, { "Mono", "모노" }, { "Legato", "레가토" }, { "Soft", "소프트" }, { "Hard", "하드" }, { "Fold", "폴드" },
            { "Free", "자유" }, { "# bars", "#마디" }, { "# bar", "#마디" }, { "#/# T", "#/# 셋잇단" }, { "#/# .", "#/# 점음표" },
            { "Up", "위로" }, { "Down", "아래로" }, { "Up/Down", "위아래" }, { "As Played", "누른 순서" }, { "Sequencer", "시퀀서" },
            { "Distortion", "디스토션" }, { "Chorus", "코러스" }, { "Phaser", "페이저" }, { "Delay", "딜레이" }, { "Reverb", "리버브" },
            // ---- graphs
            { "Load an audio file to use it as the LFO shape", "오디오 파일을 불러오면 LFO 파형으로 쓸 수 있어요" },
            { "Load an audio file to build a wavetable", "오디오 파일을 불러오면 웨이브테이블을 만들 수 있어요" },
            { "Load an audio file to play it as a sample", "오디오 파일을 불러오면 샘플로 연주할 수 있어요" },
            { "not used in the matrix", "매트릭스에서 사용 안 함" }, { "no routing set", "대상 없음" },
            { "OUTPUT MIX", "출력 믹스" }, { "OSC #", "오실 #" }, { "MIX", "믹스" }, { "NOISE", "노이즈" },
            { "LOW-PASS #", "로우패스 #" }, { "HIGH-PASS", "하이패스" }, { "BAND-PASS", "밴드패스" }, { "NOTCH", "노치" },
            { "L / R delay modulation", "좌/우 딜레이 변조" }, { "notches sweep between the faint curves", "흐린 곡선 사이로 노치가 움직여요" },
            { "tail ~ %1 s", "잔향 약 %1초" }, { "Frame", "프레임" },
            { "drop audio file here", "오디오 파일을 놓으세요" }, { "built-in wavetable", "내장 웨이브테이블" },
            { "Load audio file", "오디오 파일 불러오기" }, { "Couldn't load file", "파일을 불러올 수 없어요" },
            { "Unsupported, silent or empty audio file:", "지원하지 않거나 소리가 없는 파일이에요:" },
            { "SOURCE", "소스" }, { "TARGET", "대상" }, { "AMOUNT", "양" },
            { "Playing from the lowest held key.  Drag bars for pitch, click dots to mute.", "누른 건반 중 가장 낮은 음부터 연주해요.  막대를 끌어 음높이를 바꾸고, 점을 눌러 음소거하세요." },
            { "Set Arp mode to Sequencer to play this pattern.  Drag bars for pitch, click dots to mute.", "아르페지오 모드를 '시퀀서'로 바꾸면 연주돼요.  막대를 끌어 음높이를 바꾸고, 점을 눌러 음소거하세요." },
            { "drag to reorder  |  click to switch on / off", "끌어서 순서 변경  |  눌러서 켜기 / 끄기" },
            { "OUTPUT WAVEFORM", "출력 파형" }, { "OUTPUT SPECTRUM", "출력 스펙트럼" }, { "click to switch view", "눌러서 보기 전환" }, { "auto-scaled x%1", "자동 확대 x%1" },
            // ---- dialogs and status line
            { "Save preset", "프리셋 저장" }, { "Name for your preset:", "프리셋 이름:" }, { "Saved preset \"%1\"", "프리셋 \"%1\"을(를) 저장했어요" },
            { "Could not save the preset.", "프리셋을 저장하지 못했어요." }, { "Could not load preset \"%1\"", "프리셋 \"%1\"을(를) 불러오지 못했어요" },
            { "Anthropic API key", "Anthropic API 키" }, { "API key", "API 키" }, { "Model", "모델" },
            { "Create a key at console.anthropic.com. It is stored as plain text in settings.xml in your user folder and is only sent to api.anthropic.com.",
              "console.anthropic.com에서 키를 만드세요. 키는 사용자 폴더의 settings.xml에 일반 텍스트로 저장되고, api.anthropic.com으로만 전송돼요." },
            { "API key cleared.", "API 키를 지웠어요." }, { "API key saved.", "API 키를 저장했어요." },
            { "Random sound. Undo (right of the AI bar) brings the old one back.", "무작위 소리예요. '되돌리기'를 누르면 이전 소리로 돌아가요." },
            { "Mutated the current sound a little. Press again for more, Undo to go back.", "지금 소리를 조금 바꿨어요. 더 바꾸려면 다시, 돌아가려면 '되돌리기'를 누르세요." },
            { "Nothing to undo yet.", "아직 되돌릴 것이 없어요." }, { "Restored the previous sound.", "이전 소리로 되돌렸어요." },
            { "Type a description first.", "먼저 설명을 입력하세요." }, { "Add your Anthropic API key first.", "먼저 Anthropic API 키를 입력하세요." },
            { "Claude is building your sound...", "클로드가 소리를 만들고 있어요..." },
            { "Claude is working out which controls to move...", "클로드가 어떤 값을 바꿀지 생각하고 있어요..." },
            { "The sound changed while Claude was thinking. Ask again for the new sound.", "클로드가 생각하는 동안 소리가 바뀌었어요. 다시 요청하세요." },
            { "Prompt copied. Paste it into Claude, copy the reply, then press Paste reply.", "프롬프트를 복사했어요. 클로드에 붙여넣고, 답변을 복사한 뒤 '답변 붙여넣기'를 누르세요." },
            { "The clipboard is empty. Copy Claude's reply first.", "클립보드가 비어 있어요. 먼저 클로드의 답변을 복사하세요." },
            { "That is the prompt itself. Paste it into Claude, then copy Claude's reply.", "이건 프롬프트예요. 클로드에 붙여넣은 다음 답변을 복사하세요." },
            { "The sound was replaced since you copied the prompt. Press Suggest a change again.", "프롬프트를 복사한 뒤 소리가 바뀌었어요. '변화 제안받기'를 다시 누르세요." },
            { "No sound or lesson found on the clipboard. Copy Claude's whole reply.", "클립보드에 소리나 레슨이 없어요. 클로드의 답변 전체를 복사하세요." },
            { "No JSON object found in the text.", "텍스트에서 JSON을 찾지 못했어요." }, { "The text is not valid JSON.", "올바른 JSON이 아니에요." },
            { "The JSON has no \"params\" object.", "JSON에 \"params\"가 없어요." },
            { "Applied \"%1\" (%2 parameters)", "\"%1\" 적용 완료 (파라미터 %2개)" },
            { "Applied \"%1\" (%2 parameters, %3 ignored)", "\"%1\" 적용 완료 (파라미터 %2개, %3개 무시)" },
            { "Play it, then ask for a change.", "연주해 보고, 바꾸고 싶은 점을 요청하세요." },
            { "Could not reach api.anthropic.com. Check your internet connection.", "api.anthropic.com에 연결할 수 없어요. 인터넷 연결을 확인하세요." },
            { "The reply was cut off before it finished. Try again or simplify the description.", "답변이 중간에 끊겼어요. 다시 시도하거나 설명을 간단히 해 보세요." },
            { "Claude declined this request. Try rewording the description.", "클로드가 이 요청을 거절했어요. 설명을 바꿔 보세요." },
            { "Claude's reply could not be read as a lesson. Please try again.", "클로드의 답변을 레슨으로 읽을 수 없어요. 다시 시도하세요." },
            { "Claude had no changes to suggest for this sound. Try describing the change differently.", "클로드가 제안할 변화가 없어요. 다르게 설명해 보세요." },
            { "Lesson ended. Undo brings back the sound from before it.", "레슨을 마쳤어요. '되돌리기'를 누르면 레슨 전 소리로 돌아가요." },
            { "%1 of %2 done.", "%2단계 중 %1단계 완료." },
            // ---- lessons
            { "Back", "이전" }, { "Next", "다음" }, { "Do it for me", "대신 해 주기" }, { "End lesson", "레슨 끝내기" },
            { "Lesson complete", "레슨 완료" }, { "Play a few notes and listen to the difference.", "건반을 눌러 달라진 소리를 들어 보세요." },
            { "Ask for another change whenever you like, or press Undo to hear the sound you started from.",
              "언제든 다른 변화를 요청하거나, '되돌리기'를 눌러 처음 소리를 들어 보세요." },
            { "Step %1 of %2", "%2단계 중 %1단계" }, { "Well done, that's it!", "잘했어요, 바로 그거예요!" },
            { "Now %1     Goal %2", "지금 %1     목표 %2" }, { "Switch it on", "켜세요" }, { "Switch it off", "끄세요" },
            { "Change it to \"%1\"", "\"%1\"(으)로 바꾸세요" }, { "Turn it up to %1", "%1까지 올리세요" }, { "Turn it down to %1", "%1까지 내리세요" },
            // ---- factory presets
            { "Init", "초기 상태" }, { "Pad - Warm", "패드 - 따뜻함" }, { "Pad - Detuned Saws", "패드 - 디튠 톱니파" }, { "Pad - Strings", "패드 - 스트링" },
            { "Pad - Gated", "패드 - 게이트" }, { "Pad - Ocean Noise", "패드 - 바다 노이즈" }, { "Brass - Section", "브라스 - 섹션" },
            { "Lead - Soft", "리드 - 부드러움" }, { "Lead - Rave Stab", "리드 - 레이브 스탭" }, { "Pluck - Synth", "플럭 - 신스" },
            { "Keys - Glass", "건반 - 유리" }, { "Keys - Mellow", "건반 - 포근함" }, { "Keys - Bell", "건반 - 종" }, { "Bass - Sub", "베이스 - 서브" },
            { "Bass - Acid", "베이스 - 애시드" }, { "Bass - Wobble", "베이스 - 워블" }, { "Bass - Dirty Mono", "베이스 - 거친 모노" },
            { "FX - Laser Zap", "효과음 - 레이저" }, { "Pad - Supersaw", "패드 - 슈퍼소우" }, { "Lead - Legato Glide", "리드 - 레가토 글라이드" },
            { "Bass - Mono Glide", "베이스 - 모노 글라이드" }, { "Arp - Pluck Up", "아르페지오 - 플럭 상승" }, { "Seq - Acid 16", "시퀀스 - 애시드 16" },
            { "Pad - Phase Dream", "패드 - 페이즈 드림" }, { "Dark - Industrial Drone", "다크 - 인더스트리얼 드론" }, { "Dark - Spooky Bells", "다크 - 으스스한 종" },
            { "Pad - Choir Vowels", "패드 - 합창 모음" }, { "Pad - Glass Morph", "패드 - 유리 모핑" }, { "Pad - Comb Drift", "패드 - 콤 드리프트" },
            { "Pad - Reed Ensemble", "패드 - 리드 앙상블" }, { "Pad - Hollow to Full", "패드 - 텅 빔에서 꽉 참" }, { "Keys - Drawbar Organ", "건반 - 드로바 오르간" },
            { "Keys - FM Tines", "건반 - FM 타인" }, { "Lead - Talking Wah", "리드 - 토킹 와" }, { "Lead - Sync Sweep", "리드 - 싱크 스윕" },
            { "Lead - Wavefold Scream", "리드 - 웨이브폴드 스크림" }, { "Lead - PWM Classic", "리드 - 클래식 PWM" }, { "Lead - Reed Solo", "리드 - 리드 솔로" },
            { "Bass - Resonant Growl", "베이스 - 공명 그로울" }, { "Bass - Fold Sub", "베이스 - 폴드 서브" }, { "Bass - FM Grind", "베이스 - FM 그라인드" },
            { "Bass - Comb Wobble", "베이스 - 콤 워블" }, { "Pluck - Glass Mallet", "플럭 - 유리 말렛" }, { "Pluck - Bit Crush", "플럭 - 비트 크러시" },
            { "Pluck - Sweep Stab", "플럭 - 스윕 스탭" }, { "Arp - Hard Sync Run", "아르페지오 - 하드 싱크 런" }, { "Seq - Vowel Bounce", "시퀀스 - 모음 바운스" },
            { "FX - Digital Rain", "효과음 - 디지털 비" }, { "FX - Alien Choir", "효과음 - 외계인 합창" }, { "Dark - Metal Gong", "다크 - 금속 징" },
            { "Dark - Grit Drone", "다크 - 거친 드론" },
        };
        std::map<juce::String, juce::String> m;
        for (const auto& p : pairs)
            m[juce::String::fromUTF8 (p[0])] = juce::String::fromUTF8 (p[1]);
        return m;
    }();
    return d;
}

// Looks a text up in the dictionary, whatever the current language. Numbers may be written as # in a key:
// "Osc# Level" covers "Osc1 Level", "Osc2 Level" and "Osc3 Level".
inline bool find (const juce::String& en, juce::String& out)
{
    const auto& d = dictionary();
    if (const auto it = d.find (en); it != d.end())
    {
        out = it->second;
        return true;
    }

    juce::String key;
    juce::StringArray numbers;
    for (int i = 0; i < en.length();)
    {
        if (! juce::CharacterFunctions::isDigit (en[i]))
        {
            key += en[i++];
            continue;
        }
        juce::String n;
        while (i < en.length() && juce::CharacterFunctions::isDigit (en[i]))
            n += en[i++];
        numbers.add (n);
        key += "#";
    }
    const auto it = numbers.isEmpty() ? d.end() : d.find (key);
    if (it == d.end())
        return false;

    out.clear();
    int k = 0;
    for (int i = 0; i < it->second.length(); ++i)
    {
        if (it->second[i] == '#') out += numbers[k++];
        else                      out += it->second[i];
    }
    return true;
}

inline juce::String t (const juce::String& en)
{
    juce::String out;
    return korean() && find (en, out) ? out : en;
}

// t() plus values: Lang::f ("Step %1 of %2", { "1", "4" }). Values are filled in one pass, so text inside them is left alone.
inline juce::String f (const juce::String& en, const juce::StringArray& values)
{
    const auto text = t (en);
    juce::String out;
    for (int i = 0; i < text.length(); ++i)
    {
        const int k = text[i] == '%' && i + 1 < text.length() ? (int) text[i + 1] - '1' : -1;
        if (k >= 0 && k < values.size())
        {
            out += values[k];
            ++i;
        }
        else
            out += text[i];
    }
    return out;
}

//==============================================================================
// Re-labels a component tree. The English text is remembered on first sight, so this can be called again
// after every switch. Components marked dynamic() set their own text.
inline void dynamic (juce::Component& c) { c.getProperties().set ("ownText", true); }

inline void apply (juce::Component& root)
{
    auto& props = root.getProperties();
    if (! props.contains ("ownText"))
    {
        auto english = [&props] (const juce::String& now)
        {
            if (! props.contains ("en"))
                props.set ("en", now);
            return props["en"].toString();
        };

        if (auto* slider = dynamic_cast<juce::Slider*> (&root))
        {
            slider->updateText();
        }
        else if (auto* label = dynamic_cast<juce::Label*> (&root))
        {
            label->setText (t (english (label->getText())), juce::dontSendNotification);
            if (! props.contains ("size"))
                props.set ("size", label->getFont().getHeight());
            label->setFont (label->getFont().withHeight ((float) props["size"] * textScale()));
        }
        else if (auto* button = dynamic_cast<juce::TextButton*> (&root))
        {
            button->setButtonText (t (english (button->getButtonText())));
        }
        else if (auto* box = dynamic_cast<juce::ComboBox*> (&root))
        {
            juce::StringArray items;
            for (int i = 0; i < box->getNumItems(); ++i)
                items.add (box->getItemText (i));
            const auto keys = juce::StringArray::fromLines (english (items.joinIntoString ("\n")));
            const int selected = box->getSelectedId();
            for (int i = 0; i < box->getNumItems() && i < keys.size(); ++i)
                box->changeItemText (box->getItemId (i), t (keys[i]));
            box->setSelectedId (selected, juce::dontSendNotification);
        }
    }

    if (dynamic_cast<juce::Slider*> (&root) == nullptr && dynamic_cast<juce::ComboBox*> (&root) == nullptr)
        for (auto* child : root.getChildren())
            apply (*child);
}

//==============================================================================
// The choice is kept in its own small file, separate from the API key.
inline void load (const juce::File& file)
{
    state().store (file.loadFileAsString().trim() == "ko" ? 1 : 0);
}

inline void set (bool toKorean, const juce::File& file)
{
    state().store (toKorean ? 1 : 0);
    ++generation();
    file.replaceWithText (toKorean ? "ko" : "en");
}
} // namespace Lang
