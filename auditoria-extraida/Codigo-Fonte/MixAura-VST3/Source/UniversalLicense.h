#pragma once
#include <JuceHeader.h>
#include <atomic>
#include <thread>

class UniversalLicense
{
public:
    static UniversalLicense& get();
    bool isAuthorized() const noexcept { return authorized.load(); }
    juce::String getStatus() const;
    juce::String getGmail() const;
    void beginActivation (const juce::String& key, const juce::String& gmail);
    void confirmCode (const juce::String& code);
    void refresh();

private:
    UniversalLicense();
    ~UniversalLicense();
    UniversalLicense (const UniversalLicense&) = delete;
    UniversalLicense& operator= (const UniversalLicense&) = delete;
    void load();
    void save();
    bool post (const juce::var& request, juce::var& verifiedPayload, juce::String& error);
    bool verifySignedResponse (const juce::var& outer, juce::var& payload, juce::String& error);
    juce::String getDeviceId();
    void setStatus (const juce::String& s);

    mutable juce::CriticalSection lock;
    juce::String key, gmail, deviceId, verificationId, status { "Licença ainda não ativada." };
    std::atomic<bool> authorized { false }, busy { false };
    std::thread worker;
};

class UniversalLicensePanel : public juce::Component, private juce::Timer
{
public:
    UniversalLicensePanel();
    void paint (juce::Graphics&) override;
    void resized() override;
private:
    void timerCallback() override;
    juce::Label title, status;
    juce::TextEditor key, gmail, code;
    juce::TextButton sendButton { "ENVIAR CÓDIGO" }, confirmButton { "CONFIRMAR E ATIVAR" };
};
