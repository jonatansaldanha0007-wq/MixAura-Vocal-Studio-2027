#include "UniversalLicense.h"
#include <sodium.h>
#if JUCE_WINDOWS
 #include <windows.h>
 #include <wincrypt.h>
 #pragma comment(lib, "Crypt32.lib")
#endif

namespace
{
const juce::String kApi = "https://7rkslqz24g.zite.so/api/v2/universal";
const char* kPinnedPublicKey = "pUWeIZzaqh78g7QqgYTMSsVl1IAJpyV7PA60YlqGwzM=";
const juce::String kProduct = "mixaura-vocal-premium";

juce::File stateFile()
{
    auto root = juce::File::getSpecialLocation (juce::File::userApplicationDataDirectory).getChildFile ("SONIVEX");
    root.createDirectory();
    return root.getChildFile ("universal-license.dat");
}
juce::String protect (const juce::String& plain)
{
#if JUCE_WINDOWS
    auto input = juce::MemoryBlock (plain.toRawUTF8(), plain.getNumBytesAsUTF8());
    DATA_BLOB in { (DWORD) input.getSize(), (BYTE*) input.getData() }, out {};
    if (CryptProtectData (&in, L"SONIVEX Universal License", nullptr, nullptr, nullptr, CRYPTPROTECT_UI_FORBIDDEN, &out))
    {
        const auto encoded = juce::Base64::toBase64 (out.pbData, out.cbData); LocalFree (out.pbData);
        return encoded;
    }
#endif
    return plain;
}
juce::String unprotect (const juce::String& stored)
{
#if JUCE_WINDOWS
    juce::MemoryOutputStream decoded;
    if (juce::Base64::convertFromBase64 (decoded, stored))
    {
        const auto& b = decoded.getMemoryBlock();
        if (b.getSize() == 0) return stored;
    {
        DATA_BLOB in { (DWORD) b.getSize(), (BYTE*) b.getData() }, out {};
        if (CryptUnprotectData (&in, nullptr, nullptr, nullptr, nullptr, 0, &out))
        {
            juce::String result (juce::String::fromUTF8 ((const char*) out.pbData, (int) out.cbData));
            LocalFree (out.pbData); return result;
        }
    }
    }
#endif
    return stored;
}
juce::var parseJson (const juce::String& s)
{
    juce::var v; juce::JSON::parse (s, v); return v;
}
}

UniversalLicense& UniversalLicense::get()
{
    static UniversalLicense instance;
    return instance;
}
UniversalLicense::UniversalLicense()
{
    if (sodium_init() < 0) setStatus ("Falha ao iniciar verificação criptográfica.");
    load();
    if (key.isNotEmpty() && gmail.isNotEmpty()) refresh();
}
UniversalLicense::~UniversalLicense() { if (worker.joinable()) worker.join(); }
void UniversalLicense::setStatus (const juce::String& s)
{
    const juce::ScopedLock sl (lock); status = s;
}
juce::String UniversalLicense::getStatus() const { const juce::ScopedLock sl (lock); return status; }
juce::String UniversalLicense::getGmail() const { const juce::ScopedLock sl (lock); return gmail; }
void UniversalLicense::load()
{
    const auto f = stateFile();
    if (! f.existsAsFile()) { deviceId = juce::Uuid().toString(); return; }
    const auto root = parseJson (unprotect (f.loadFileAsString()));
    if (auto* o = root.getDynamicObject())
    {
        key = o->getProperty ("key").toString();
        gmail = o->getProperty ("gmail").toString();
        deviceId = o->getProperty ("deviceId").toString();
    }
    if (deviceId.isEmpty()) deviceId = juce::Uuid().toString();
}
void UniversalLicense::save()
{
    juce::DynamicObject::Ptr o = new juce::DynamicObject();
    o->setProperty ("key", key); o->setProperty ("gmail", gmail); o->setProperty ("deviceId", deviceId);
    stateFile().replaceWithText (protect (juce::JSON::toString (juce::var (o.get()))));
}
juce::String UniversalLicense::getDeviceId()
{
    const juce::ScopedLock sl (lock);
    if (deviceId.isEmpty()) deviceId = juce::Uuid().toString();
    return deviceId;
}
bool UniversalLicense::verifySignedResponse (const juce::var& outer, juce::var& payload, juce::String& error)
{
    auto* obj = outer.getDynamicObject();
    if (obj == nullptr) { error = "Resposta inválida do servidor."; return false; }
    const auto raw = obj->getProperty ("payload").toString();
    const auto sigText = obj->getProperty ("signature").toString();
    if (obj->getProperty ("algorithm").toString() != "Ed25519" || raw.isEmpty() || sigText.isEmpty())
    { error = "Resposta sem assinatura digital."; return false; }
    juce::MemoryOutputStream sigOut, pubOut;
    if (! juce::Base64::convertFromBase64 (sigOut, sigText) || ! juce::Base64::convertFromBase64 (pubOut, kPinnedPublicKey))
    { error = "Assinatura digital em formato inválido."; return false; }
    const auto& sig = sigOut.getMemoryBlock();
    const auto& pub = pubOut.getMemoryBlock();
    if (sig.getSize() != crypto_sign_BYTES || pub.getSize() != crypto_sign_PUBLICKEYBYTES
        || crypto_sign_verify_detached ((const unsigned char*) sig.getData(), (const unsigned char*) raw.toRawUTF8(),
                                        raw.getNumBytesAsUTF8(), (const unsigned char*) pub.getData()) != 0)
    { error = "A assinatura digital do servidor não confere. A licença não foi aceita."; return false; }
    payload = parseJson (raw);
    if (payload.isVoid()) { error = "Conteúdo assinado inválido."; return false; }
    return true;
}
bool UniversalLicense::post (const juce::var& request, juce::var& verifiedPayload, juce::String& error)
{
    auto url = juce::URL (kApi).withPOSTData (juce::JSON::toString (request));
    auto stream = url.createInputStream (juce::URL::InputStreamOptions (juce::URL::ParameterHandling::inAddress)
        .withConnectionTimeoutMs (12000)
        .withHttpRequestCmd ("POST")
        .withExtraHeaders ("Content-Type: application/json\r\nAccept: application/json\r\n"));
    if (! stream) { error = "Não foi possível conectar ao servidor SONIVEX. Verifique sua internet."; return false; }
    const auto response = stream->readEntireStreamAsString();
    if (! verifySignedResponse (parseJson (response), verifiedPayload, error)) return false;
    auto* p = verifiedPayload.getDynamicObject();
    if (p == nullptr || ! (bool) p->getProperty ("valid"))
    {
        error = p != nullptr ? p->getProperty ("message").toString() : "Licença recusada pelo servidor.";
        if (error.isEmpty()) error = "Licença recusada pelo servidor.";
        return false;
    }
    return true;
}
void UniversalLicense::beginActivation (const juce::String& newKey, const juce::String& newGmail)
{
    if (busy.exchange (true)) return;
    const auto cleanKey = newKey.trim().toUpperCase(), cleanEmail = newGmail.trim().toLowerCase();
    setStatus ("Solicitando código de confirmação...");
    if (worker.joinable()) worker.join();
    worker = std::thread ([this, cleanKey, cleanEmail]
    {
        juce::String error;
        juce::DynamicObject::Ptr req = new juce::DynamicObject();
        req->setProperty ("action", "start-verification"); req->setProperty ("licenseKey", cleanKey);
        req->setProperty ("gmail", cleanEmail); req->setProperty ("deviceId", getDeviceId());
        req->setProperty ("deviceName", juce::SystemStats::getComputerName()); req->setProperty ("productCode", kProduct);
        juce::var payload;
        if (post (juce::var (req.get()), payload, error))
        {
            const juce::ScopedLock sl (lock);
            key = cleanKey; gmail = cleanEmail; verificationId = payload.getProperty ("verificationId", {}).toString();
            save(); status = "Código enviado ao Gmail. Digite o código de 6 dígitos.";
        }
        else setStatus (error);
        busy.store (false);
    });
}
void UniversalLicense::confirmCode (const juce::String& code)
{
    if (busy.exchange (true)) return;
    const auto cleanCode = code.trim();
    setStatus ("Confirmando código...");
    if (worker.joinable()) worker.join();
    worker = std::thread ([this, cleanCode]
    {
        juce::String localVerification, localDevice;
        { const juce::ScopedLock sl (lock); localVerification = verificationId; localDevice = deviceId; }
        juce::String error;
        juce::DynamicObject::Ptr req = new juce::DynamicObject();
        req->setProperty ("action", "verify-email"); req->setProperty ("verificationId", localVerification);
        req->setProperty ("code", cleanCode); req->setProperty ("deviceId", localDevice);
        req->setProperty ("deviceName", juce::SystemStats::getComputerName()); req->setProperty ("productCode", kProduct);
        juce::var payload;
        if (post (juce::var (req.get()), payload, error))
        {
            authorized.store (true); setStatus ("MixAura Vocal Premium ativado neste computador."); save();
        }
        else setStatus (error);
        busy.store (false);
    });
}
void UniversalLicense::refresh()
{
    if (busy.exchange (true)) return;
    if (worker.joinable()) worker.join();
    worker = std::thread ([this]
    {
        juce::String localKey, localEmail, localDevice;
        { const juce::ScopedLock sl (lock); localKey = key; localEmail = gmail; localDevice = deviceId; }
        juce::DynamicObject::Ptr req = new juce::DynamicObject();
        req->setProperty ("action", "validate"); req->setProperty ("licenseKey", localKey);
        req->setProperty ("gmail", localEmail); req->setProperty ("deviceId", localDevice);
        req->setProperty ("productCode", kProduct);
        juce::var payload; juce::String error;
        if (post (juce::var (req.get()), payload, error))
        {
            authorized.store (true);
            const auto type = payload.getProperty ("licenseType", {}).toString();
            setStatus (type == "Teste gratuito 7 dias" ? "Licença válida — teste de 7 dias." : "Licença permanente ativa.");
        }
        else { authorized.store (false); setStatus (error); }
        busy.store (false);
    });
}

UniversalLicensePanel::UniversalLicensePanel()
{
    title.setText ("ATIVAÇÃO UNIVERSAL SONIVEX", juce::dontSendNotification);
    title.setFont (juce::Font (20.0f, juce::Font::bold));
    title.setColour (juce::Label::textColourId, juce::Colour (0xfff2c14e));
    addAndMakeVisible (title);
    for (auto* e : { &key, &gmail, &code }) { e->setColour (juce::TextEditor::backgroundColourId, juce::Colour (0xff17110c)); e->setColour (juce::TextEditor::textColourId, juce::Colours::white); e->setColour (juce::TextEditor::outlineColourId, juce::Colour (0xff8a5a10)); addAndMakeVisible (*e); }
    key.setTextToShowWhenEmpty ("Chave universal SONIVEX", juce::Colours::grey);
    gmail.setTextToShowWhenEmpty ("Gmail cadastrado na licença", juce::Colours::grey);
    code.setTextToShowWhenEmpty ("Código de 6 dígitos recebido por e-mail", juce::Colours::grey);
    key.setText (juce::String(), false);
    gmail.setText (UniversalLicense::get().getGmail(), false);
    code.setInputRestrictions (6, "0123456789");
    title.setComponentID ("licenseTitle");
    key.setComponentID ("licenseKeyField");
    gmail.setComponentID ("licenseGmailField");
    code.setComponentID ("licenseCodeField");
    sendButton.setComponentID ("licenseSendCode");
    confirmButton.setComponentID ("licenseConfirm");
    status.setComponentID ("licenseStatus");
    addAndMakeVisible (sendButton); addAndMakeVisible (confirmButton); addAndMakeVisible (status);
    sendButton.onClick = [this] { UniversalLicense::get().beginActivation (key.getText(), gmail.getText()); };
    confirmButton.onClick = [this] { UniversalLicense::get().confirmCode (code.getText()); };
    // Give DialogWindow a real content size before launchAsync() measures the panel.
    setSize (440, 340);
    startTimerHz (4);
}
void UniversalLicensePanel::paint (juce::Graphics& g)
{
    g.fillAll (juce::Colour (0xff0a0705));
    g.setColour (juce::Colour (0xff8a5a10)); g.drawRoundedRectangle (getLocalBounds().toFloat().reduced (1), 10, 1.5f);
}
void UniversalLicensePanel::resized()
{
    auto r = getLocalBounds().reduced (22);
    title.setBounds (r.removeFromTop (34)); r.removeFromTop (12);
    key.setBounds (r.removeFromTop (34)); r.removeFromTop (8);
    gmail.setBounds (r.removeFromTop (34)); r.removeFromTop (8);
    sendButton.setBounds (r.removeFromTop (34)); r.removeFromTop (12);
    code.setBounds (r.removeFromTop (34)); r.removeFromTop (8);
    confirmButton.setBounds (r.removeFromTop (34)); r.removeFromTop (12);
    status.setBounds (r);
}
void UniversalLicensePanel::timerCallback()
{
    status.setText (UniversalLicense::get().getStatus(), juce::dontSendNotification);
    sendButton.setEnabled (! UniversalLicense::get().isAuthorized());
    confirmButton.setEnabled (! UniversalLicense::get().isAuthorized());
}
