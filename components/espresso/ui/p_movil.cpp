// Pantalla Móvil (diseño esMovil): un QR, tres pasos y «Listo».
//   Sin Wi-Fi: el QR une el móvil a la Wi-Fi de la placa, donde se elige la red de casa (portal de ESPHome).
//   Con Wi-Fi: el QR abre la web de ajustes, y debajo se ve la dirección de la placa.
#include "prep_util.h"

namespace espresso::ui {

namespace {

class PMovil : public Pantalla {
 public:
  void crear(lv_obj_t* raiz) override {
    titulo_ = etiqueta(raiz, F44, col::BLANCO, "", 112, ey(32, F44), 560);

    caja_ = contenedor(raiz, 40, 112, 340, 340, col::BLANCO, 16);
    pasivo(caja_);
    qr_ = lv_qrcode_create(caja_);
    lv_qrcode_set_size(qr_, 300);
    lv_qrcode_set_dark_color(qr_, c(col::FONDO));
    lv_qrcode_set_light_color(qr_, c(col::BLANCO));
    lv_obj_set_pos(qr_, 20, 20);
    pasivo(qr_);

    for (int i = 0; i < 3; i++) {
      const int y = ey(128, F40) + i * 122;
      num_[i] = etiqueta(raiz, F40, col::MOLIDO, std::to_string(i + 1).c_str(), 412, y);
      paso_[i] = etiqueta(raiz, F40, col::BLANCO, "", 440, y, 240);
    }
    linea1_ = etiqueta(raiz, F44, col::MOLIDO, "", 40, ey(476, F44), 640);
    linea2_ = etiqueta(raiz, F36, col::TEXTO3, "", 40, ey(532, F36), 640);
    lv_label_set_long_mode(linea2_, LV_LABEL_LONG_MODE_DOTS);
    lv_obj_set_height(linea2_, 46);
    boton(raiz, "Listo", Estilo::Primario, 40, 604, 640, 92, []() { flujo().volver(); }, F44);
    pintar();
  }

  // El Wi-Fi no está en la Vista: se repinta cuando cambia algo de lo que se muestra
  bool animando(const Flujo::Vista&) override { return clave() != clave_; }
  void actualizar(const Flujo::Vista&) override {
    if (clave() != clave_) pintar();
  }

 private:
  static std::string clave() {
    const Contexto& x = ctx();
    return std::to_string((int) x.red) + (x.ap ? "a" : "-") + x.ap_nombre + "|" + x.url + "|" + x.red_nombre;
  }
  // «http://192.168.1.50/» -> «192.168.1.50»
  static std::string host_de(const std::string& u) {
    std::string h = u;
    const size_t p = h.find("://");
    if (p != std::string::npos) h = h.substr(p + 3);
    while (!h.empty() && h.back() == '/') h.pop_back();
    return h;
  }
  void pintar() {
    clave_ = clave();
    const Contexto& x = ctx();
    const bool con = x.red == Red::Conectada;
    static const char* const WEB[3] = {"Abre la cámara del móvil", "Apunta al código", "Toca el enlace"};
    static const char* const RED[3] = {"Abre la cámara y apunta", "Únete a la red",
                                       "Elige tu Wi-Fi y su clave"};
    texto(titulo_, con ? "Edita en el móvil" : "Conecta el Wi-Fi");
    for (int i = 0; i < 3; i++) texto(paso_[i], con ? WEB[i] : RED[i]);

    const bool hay_qr = con || x.ap;
    mostrar(caja_, hay_qr);
    for (int i = 0; i < 3; i++) {
      mostrar(num_[i], hay_qr);
      mostrar(paso_[i], hay_qr);
    }
    if (hay_qr) {
      const std::string q = con ? x.url : "WIFI:T:nopass;S:" + x.ap_nombre + ";;";
      lv_qrcode_update(qr_, q.c_str(), (uint32_t) q.size());
    }
    if (con) {
      texto(linea1_, host_de(x.url));
      texto(linea2_, "Conectada a " + x.red_nombre);
    } else if (x.red == Red::Buscando) {
      texto(linea1_, "Conectando a tu red...");
      texto(linea2_, x.ap ? "Si no conecta, repite y revisa la clave" : "Si falla, aquí saldrá un código");
    } else {
      texto(linea1_, "Red: " + x.ap_nombre);
      texto(linea2_, "Si no se abre sola, entra en 192.168.4.1");
    }
  }

  lv_obj_t *titulo_ = nullptr, *caja_ = nullptr, *qr_ = nullptr, *linea1_ = nullptr, *linea2_ = nullptr;
  lv_obj_t *num_[3] = {}, *paso_[3] = {};
  std::string clave_;
};

}  // namespace

Pantalla* nueva_movil() { return new PMovil(); }

}  // namespace espresso::ui
