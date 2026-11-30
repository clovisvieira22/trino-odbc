#include "dsnConfigForm.hpp"

#include "../../trinoAPIWrapper/connectionConfig.hpp"
#include "../../trinoAPIWrapper/trinoQuery.hpp"
#include "../../trinoAPIWrapper/trinoExceptions.hpp"
#include "../../util/stringFromChar.hpp"
#include "../../util/textEncoding.hpp"
#include "../../util/writeLog.hpp"
#include "win32controls/buttonMaker.hpp"
#include "win32controls/comboboxMaker.hpp"
#include "win32controls/editMaker.hpp"
#include "win32controls/labelMaker.hpp"

#include <CommCtrl.h>

// Define some identifiers for buttons and fields in the edit form.
constexpr int ID_EDIT_DSN             = 101;
constexpr int ID_EDIT_HOSTNAME        = 102;
constexpr int ID_EDIT_PORT            = 103;
constexpr int ID_BUTTON_SAVE          = 104;
constexpr int ID_BUTTON_CANCEL        = 105;
constexpr int ID_COMBO_LOGLEVEL       = 106;
constexpr int ID_COMBO_AUTHMETHOD     = 107;
constexpr int ID_EDIT_OIDC_DISC       = 108;
constexpr int ID_EDIT_CLIENT_ID       = 109;
constexpr int ID_EDIT_CLIENT_SECRET   = 110;
constexpr int ID_EDIT_OIDC_SCOPE      = 111;
constexpr int ID_STATIC_OIDC_DISC     = 112;
constexpr int ID_STATIC_CLIENT_ID     = 113;
constexpr int ID_STATIC_CLIENT_SECRET = 114;
constexpr int ID_STATIC_OIDC_SCOPE    = 115;
constexpr int ID_EDIT_USER            = 116;
constexpr int ID_EDIT_PASSWORD        = 117;
constexpr int ID_BUTTON_TEST          = 118;
constexpr int ID_STATIC_SSL_NOTE      = 119;
constexpr int BUF_LEN                 = 1024;

// Vertical position of the button row.
constexpr int BUTTON_ROW_Y = 205;


std::string NOT_REQUIRED = "<Not Required>";

// Simple constructor that saves a copy of the parent window handle.
DSNForm::DSNForm(HWND parent, std::map<std::string, std::string> attributes) {
  this->parent = parent;
  if (attributes.count("DSN") > 0) {
    this->configResult.setDSN(attributes.at("DSN"));
  }
  if (attributes.count("hostname") > 0) {
    this->configResult.setHostname(attributes.at("hostname"));
  }
  if (attributes.count("port") > 0) {
    this->configResult.setPort(attributes.at("port"));
  }
  if (attributes.count("loglevel") > 0) {
    this->configResult.setLogLevel(attributes.at("loglevel"));
  }
  if (attributes.count("authmethod") > 0) {
    this->configResult.setAuthMethod(attributes.at("authmethod"));
  }
  if (attributes.count("oidcDiscoveryUrl") > 0) {
    this->configResult.setOidcDiscoveryUrl(attributes.at("oidcDiscoveryUrl"));
  }
  if (attributes.count("clientId") > 0) {
    this->configResult.setClientId(attributes.at("clientId"));
  }
  if (attributes.count("clientSecret") > 0) {
    this->configResult.setClientSecret(attributes.at("clientSecret"));
  }
  if (attributes.count("oidcScope") > 0) {
    this->configResult.setOidcScope(attributes.at("oidcScope"));
  }
  if (attributes.count("uid") > 0) {
    this->configResult.setUser(attributes.at("uid"));
  }
}

// Copy every value currently shown in the form into a DriverConfig.
// The form only offers user name + password, so the auth method is always
// Basic Auth. The other auth methods remain usable from a connection string.
static void readFormIntoConfig(HWND hwnd, DriverConfig* config) {
  char buf[BUF_LEN] = {0};

  config->setDSN(getEditText(GetDlgItem(hwnd, ID_EDIT_DSN)));
  config->setHostname(getEditText(GetDlgItem(hwnd, ID_EDIT_HOSTNAME)));
  std::string port = getEditText(GetDlgItem(hwnd, ID_EDIT_PORT));
  if (port.empty()) {
    port = "8443";
  }
  try {
    int portNumber = std::stoi(port);
    if (portNumber <= 0 or portNumber > 65535) {
      throw std::out_of_range("port");
    }
    config->setPort(static_cast<uint16_t>(portNumber));
  } catch (const std::exception&) {
    throw std::invalid_argument("Porta inválida: " + port);
  }

  HWND logLevelItem = GetDlgItem(hwnd, ID_COMBO_LOGLEVEL);
  LRESULT logIndex  = SendMessage(logLevelItem, CB_GETCURSEL, 0, 0);
  SendMessage(logLevelItem, CB_GETLBTEXT, logIndex, (LPARAM)buf);
  config->setLogLevel(std::string(buf));

  config->setAuthMethod(AM_BASIC_AUTH);
  config->setUser(getEditText(GetDlgItem(hwnd, ID_EDIT_USER)));
  config->setPassword(getEditText(GetDlgItem(hwnd, ID_EDIT_PASSWORD)));
}

// Show a message box. Texts are written in UTF-8 in the source code and
// must be converted to the ANSI code page for the "A" Win32 API.
static int showMessage(HWND hwnd,
                       const std::string& text,
                       const std::string& title,
                       UINT flags) {
  return MessageBox(
      hwnd, utf8ToAnsi(text).c_str(), utf8ToAnsi(title).c_str(), flags);
}

// Show or hide the note telling that certificate checks are off.
static void updateSslNote(HWND hwnd, const DriverConfig& config) {
  HWND note = GetDlgItem(hwnd, ID_STATIC_SSL_NOTE);
  if (note) {
    DriverConfig copy = config;
    SetWindowText(note,
                  copy.getSslVerify()
                      ? ""
                      : utf8ToAnsi("Atenção: o certificado TLS do servidor não "
                                   "está sendo verificado neste DSN.")
                            .c_str());
  }
}

// Run "SELECT current_user" with the values in the form and report the
// outcome in a message box. Nothing is written to the server.
static void testConnection(HWND hwnd, DriverConfig* formConfig) {
  const std::string title = "Trino ODBC - Testar conexão";
  HCURSOR oldCursor       = SetCursor(LoadCursor(NULL, IDC_WAIT));

  // Start from the form's current configuration, so settings that are not
  // shown as fields (such as sslVerify) are kept.
  DriverConfig config = *formConfig;
  std::string message;
  UINT icon                = MB_ICONERROR;
  bool offerToSkipTlsCheck = false;

  try {
    readFormIntoConfig(hwnd, &config);
    if (config.getHostname().empty()) {
      throw std::invalid_argument("Informe o servidor.");
    }
    if (config.getUser().empty()) {
      throw std::invalid_argument("Informe o usuário.");
    }
    ConnectionConfig connectionConfig(config.getHostname(),
                                      config.getPortNum(),
                                      config.getAuthMethodEnum(),
                                      config.getDSN(),
                                      config.getOidcDiscoveryUrl(),
                                      config.getClientId(),
                                      config.getClientSecret(),
                                      config.getOidcScope(),
                                      config.getGrantType(),
                                      config.getTokenEndpoint(),
                                      config.getUser(),
                                      config.getPassword(),
                                      config.getSslVerify());
    std::string currentUser;
    {
      TrinoQuery query(&connectionConfig);
      query.setQuery("SELECT current_user");
      query.post();
      query.poll(ToCompletion);
      if (query.hasError()) {
        throw std::runtime_error(query.getError().message);
      }
      if (query.getCurrentRowCount() > 0) {
        const json& row = query.getRowAtIndex(0);
        if (row.is_array() && !row.empty() && row[0].is_string()) {
          currentUser = row[0].get<std::string>();
        }
      }
    }
    std::string version = connectionConfig.getTrinoServerVersion();
    connectionConfig.disconnect();

    message = "Conexão bem-sucedida.\n\nServidor: " + config.getHostname() +
              ":" + config.getPortStr() + "\nVersão do Trino: " +
              (version.empty() ? "(desconhecida)" : version) +
              "\nConectado como: " +
              (currentUser.empty() ? "(desconhecido)" : currentUser);
    if (!config.getSslVerify()) {
      message += "\n\nAtenção: o certificado TLS não foi verificado.";
    }
    icon = MB_ICONINFORMATION;
  } catch (const TrinoConnectError& e) {
    message = std::string("Falha na conexão.\n\n") + e.what();
    if (e.sqlState == "28000") {
      message = "Falha na conexão: usuário ou senha recusados pelo "
                "servidor.\n\n" +
                std::string(e.what());
    }
    offerToSkipTlsCheck = e.isCertificateError() and config.getSslVerify();
  } catch (const std::exception& e) {
    message = std::string("Falha na conexão.\n\n") + e.what();
  }

  SetCursor(oldCursor);
  WriteLog(LL_INFO, "  Test connection result: " + message);

  if (offerToSkipTlsCheck) {
    std::string question =
        message +
        "\n\nO certificado do servidor não foi aceito por este "
        "computador. Isso é comum em servidores internos (certificado da "
        "própria empresa, ou emitido para um nome e não para o IP).\n\n"
        "Deseja desligar a verificação do certificado neste DSN e testar "
        "de novo? A conexão continua criptografada, mas o driver deixa de "
        "confirmar a identidade do servidor.";
    int answer =
        showMessage(hwnd, question, title, MB_YESNO | MB_ICONWARNING);
    if (answer == IDYES) {
      formConfig->setSslVerify(false);
      updateSslNote(hwnd, *formConfig);
      testConnection(hwnd, formConfig);
    }
    return;
  }
  showMessage(hwnd, message, title, MB_OK | icon);
}


LRESULT CALLBACK WINDOW_CB(HWND hwnd, UINT uMsg, WPARAM wParam, LPARAM lParam) {
  // This is the window "procedure" for the DSN Config window, which is
  // essentially a callback function. This is where we interact with the window
  // to extract values from it.
  DriverConfig* driverConfigPtr = nullptr;
  if (uMsg == WM_CREATE) {
    CREATESTRUCT* pCreate = reinterpret_cast<CREATESTRUCT*>(lParam);
    driverConfigPtr = reinterpret_cast<DriverConfig*>(pCreate->lpCreateParams);
    SetWindowLongPtr(
        hwnd, GWLP_USERDATA, reinterpret_cast<LONG_PTR>(driverConfigPtr));
  } else {
    driverConfigPtr =
        reinterpret_cast<DriverConfig*>(GetWindowLongPtr(hwnd, GWLP_USERDATA));
  }

  switch (uMsg) {
    case WM_COMMAND: {
      WriteLog(LL_TRACE, "  WM_COMMAND executing");
      switch (LOWORD(wParam)) {
        case ID_BUTTON_SAVE: {
          WriteLog(LL_TRACE, "  ID_BUTTON_SAVE executing");
          try {
            readFormIntoConfig(hwnd, driverConfigPtr);
            if (driverConfigPtr->getDSN().empty()) {
              throw std::invalid_argument("informe o nome do DSN.");
            }
          } catch (std::exception& e) {
            showMessage(hwnd,
                        std::string("Valor inválido: ") + e.what(),
                        "Trino ODBC",
                        MB_OK | MB_ICONERROR);
            break;
          }
          driverConfigPtr->setIsSaved(true);

          DestroyWindow(hwnd);
          break;
        }
        case ID_BUTTON_TEST: {
          WriteLog(LL_TRACE, "  ID_BUTTON_TEST executing");
          testConnection(hwnd, driverConfigPtr);
          break;
        }
        case ID_BUTTON_CANCEL: {
          WriteLog(LL_TRACE, "  ID_BUTTON_CANCEL executing");
          driverConfigPtr->setIsSaved(false);

          DestroyWindow(hwnd);
          break;
        }
        default: {
          break;
        }
      }
      break;
    }
    case WM_DESTROY: {
      WriteLog(LL_TRACE, "  WM_DESTROY executing");
      PostQuitMessage(0);
      break;
    }
    default: {
      return DefWindowProc(hwnd, uMsg, wParam, lParam);
    }
  }
  return 0;
}

void DSNForm::ShowDSNForm() {
  WriteLog(LL_DEBUG, "  Creating DSN Form");
  const char className[] = "FormWindowClass";

  WNDCLASS wc      = {};
  wc.lpfnWndProc   = WINDOW_CB;
  wc.hInstance     = GetModuleHandle(NULL);
  wc.lpszClassName = className;
  // Getting data back from a window callback is tricky. The easiest way
  // to do it is to share a pointer.
  wc.cbWndExtra = sizeof(DriverConfig*);

  WriteLog(LL_TRACE, "  Registering class");
  RegisterClass(&wc);

  WriteLog(LL_TRACE, "  Creating window");
  HWND form    = CreateWindowEx(WS_EX_CLIENTEDGE,
                             className,
                             "Trino ODBC - DSN",
                             WS_OVERLAPPED | WS_VISIBLE,
                             CW_USEDEFAULT,
                             CW_USEDEFAULT,
                             625,
                             320,
                             this->parent,
                             NULL,
                             GetModuleHandle(NULL),
                             &this->configResult);
  bool visible = true;

  WriteLog(LL_TRACE, "  Creating Labels");
  labelMaker(form, 10, NULL, utf8ToAnsi("Nome do DSN:"), visible);
  labelMaker(form, 40, NULL, utf8ToAnsi("Servidor:"), visible);
  labelMaker(form, 70, NULL, utf8ToAnsi("Porta:"), visible);
  labelMaker(form, 100, NULL, utf8ToAnsi("Usuário:"), visible);
  labelMaker(form, 130, NULL, utf8ToAnsi("Senha:"), visible);
  labelMaker(form, 160, NULL, utf8ToAnsi("Log (diagnóstico):"), visible);

  WriteLog(LL_TRACE, "  Creating Text Entries");
  HWND hwndDsn      = editMaker(form, 10, ID_EDIT_DSN, visible);
  HWND hwndHostname = editMaker(form, 40, ID_EDIT_HOSTNAME, visible);
  HWND hwndPort     = editMaker(form, 70, ID_EDIT_PORT, visible);
  HWND hwndUser     = editMaker(form, 100, ID_EDIT_USER, visible);
  // The password box cannot use editMaker: ES_PASSWORD does not work together
  // with ES_MULTILINE.
  HWND hwndPassword = CreateWindow(
      "EDIT",
      "",
      WS_VISIBLE | WS_CHILD | WS_BORDER | WS_TABSTOP | ES_PASSWORD |
          ES_AUTOHSCROLL,
      165,
      130,
      425,
      20,
      form,
      reinterpret_cast<HMENU>(static_cast<UINT_PTR>(ID_EDIT_PASSWORD)),
      GetModuleHandle(NULL),
      NULL);

  // Sometimes the DSN should be read-only such as when an existing DSN is being
  // configured. In those cases, we need to set the EDIT control to readonly as
  // well.
  if (this->readOnlyDSN) {
    setEditReadOnly(hwndDsn);
  }

  WriteLog(LL_TRACE, "  Creating Log Level Combobox");
  HWND hwndLogLevel =
      comboboxMaker(form, 160, ID_COMBO_LOGLEVEL, LOG_LEVEL_NAMES);

  // The server can be typed as a bare name or IP: https:// is added
  // automatically, since Trino only accepts passwords over TLS.
  std::string hostname = this->configResult.getHostname();
  if (hostname == "https://localhost" or hostname == "localhost") {
    hostname = "";
  }

  WriteLog(LL_TRACE, "  Pre-populating the text fields");
  setEditText(hwndDsn, this->configResult.getDSN());
  setEditText(hwndHostname, hostname);
  setEditText(hwndPort,
              this->configResult.getPortNum() == 0
                  ? std::string("8443")
                  : this->configResult.getPortStr());
  setEditText(hwndUser, this->configResult.getUser());
  setEditText(hwndPassword, this->configResult.getPassword());

  WriteLog(LL_TRACE, "  Pre-poplating Comboboxes");
  setCombobox(hwndLogLevel, this->configResult.getLogLevelStr());

  WriteLog(LL_TRACE, "  Creating Buttons");
  HWND hwndTest = buttonMaker(form,
                              165,
                              ID_BUTTON_TEST,
                              utf8ToAnsi("Testar conexão"),
                              BUTTON_ROW_Y,
                              130);
  HWND hwndSave =
      buttonMaker(form, 310, ID_BUTTON_SAVE, "Salvar", BUTTON_ROW_Y);
  HWND hwndCancel =
      buttonMaker(form, 405, ID_BUTTON_CANCEL, "Cancelar", BUTTON_ROW_Y);

  // Note shown only when certificate verification is off for this DSN.
  CreateWindow("STATIC",
               "",
               WS_VISIBLE | WS_CHILD,
               10,
               BUTTON_ROW_Y + 38,
               590,
               20,
               form,
               reinterpret_cast<HMENU>(
                   static_cast<UINT_PTR>(ID_STATIC_SSL_NOTE)),
               GetModuleHandle(NULL),
               NULL);
  updateSslNote(form, this->configResult);

  MSG msg = {};
  WriteLog(LL_TRACE, "  Polling...");
  while (GetMessage(&msg, NULL, 0, 0)) {
    if (!IsDialogMessage(form, &msg)) {
      TranslateMessage(&msg);
      DispatchMessage(&msg);
    }
  }
  WriteLog(LL_TRACE, "  Polling completed");

  WriteLog(LL_TRACE, "  Unregistering class");
  UnregisterClass(className, GetModuleHandle(NULL));
}

DriverConfig DSNForm::getResult() {
  return this->configResult;
}

void DSNForm::updateConfig(DriverConfig config) {
  this->configResult = config;
}

void DSNForm::setReadOnlyDSN() {
  this->readOnlyDSN = true;
}
