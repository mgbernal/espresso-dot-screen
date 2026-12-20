// Pantalla marcador para todos los Paso que aún no tienen la suya: título, cifra principal, dos líneas de
// texto y hasta 6 botones (2 columnas x 3 filas) con las acciones del paso. Sirve para recorrer todo el flujo en la placa.
// Quien haga una pantalla de verdad la registra en ui.cpp (crear_pantalla) y este código deja de usarse para ese Paso.
#include "ui.h"

namespace espresso::ui {

namespace {

constexpr int NSLOT = 6;

class PGenerica : public Pantalla {
 public:
  explicit PGenerica(Paso p) : p_(p) {}

  void crear(lv_obj_t* raiz) override {
    tit_ = etiqueta(raiz, F52, col::BLANCO, "", 112, 28, 560);
    gran_ = etiqueta(raiz, p_ == Paso::Resultado ? F104 : F184, col::BLANCO, "", 0, 70, ANCHO, LV_TEXT_ALIGN_CENTER);
    l1_ = etiqueta(raiz, F48, col::BLANCO, "", 40, 300, 640, LV_TEXT_ALIGN_CENTER);
    l2_ = etiqueta(raiz, F38, col::TEXTO2, "", 40, 360, 640, LV_TEXT_ALIGN_CENTER);
    for (int i = 0; i < NSLOT; i++) {
      slot_[i] = boton(raiz, "", Estilo::Secundario, 40 + (i % 2) * 328, 420 + (i / 2) * 96, 312, 88, nullptr, F44);
      mostrar(slot_[i], false);
    }
    switch (p_) {
      case Paso::Grano: case Paso::Molido: case Paso::Taza: case Paso::Extraccion:
        accion(0, []() { flujo().mano(); });
        accion(1, []() { flujo().terminar(); });
        break;
      case Paso::Resultado:
        accion(0, []() { flujo().sabor(Sabor::Acido); }, "Ácido");
        accion(1, []() { flujo().sabor(Sabor::Rico); }, "Rico");
        accion(2, []() { flujo().sabor(Sabor::Amargo); }, "Amargo");
        accion(3, []() { flujo().sabor(Sabor::Saltar); }, "Saltar");
        accion(4, []() { flujo().terminar(); }, "Terminar");
        break;
      case Paso::Lavado:
        accion(0, []() { flujo().lavado_hecho(); }, "Ya está lavado");
        accion(1, []() { flujo().lavado_luego(); }, "Luego");
        break;
      case Paso::CalInicio:
        accion(0, []() { flujo().cal_afinar(); }, "Afinar");
        accion(1, []() { flujo().cal_desde_cero(); }, "Desde cero");
        break;
      case Paso::CalCero: case Paso::CalPurga: case Paso::CalGiro: case Paso::CalFin:
        accion(0, []() { flujo().siguiente(); }, "Siguiente");
        break;
      case Paso::AltaTueste:
        accion(0, []() { flujo().alta_tueste(Tueste::Claro); }, "Claro");
        accion(1, []() { flujo().alta_tueste(Tueste::Medio); }, "Medio");
        accion(2, []() { flujo().alta_tueste(Tueste::Oscuro); }, "Oscuro");
        accion(3, []() { flujo().siguiente(); }, "Siguiente");
        break;
      case Paso::AltaSage:
        accion(0, []() { flujo().alta_luego(); }, "Ajustar luego");
        accion(1, []() { flujo().alta_calibrar(); }, "Empezar los tiros");
        break;
      case Paso::Cafes:
        for (int i = 0; i < Cafes::MAX; i++) {
          lv_obj_t* f = contenedor(raiz, 40, 100 + i * 82, 640, 80, col::SUPERFICIE, 16);
          lv_obj_add_flag(f, LV_OBJ_FLAG_CLICKABLE);
          fila_nom_[i] = etiqueta(f, F44, col::BLANCO, "", 24, 0, 560);
          fila_det_[i] = etiqueta(f, F36, col::TEXTO3, "", 24, 42, 560);
          fila_[i] = f;
          al_pulsar(f, [i]() { flujo().usar_cafe(i); });
          al_mantener(f, [i]() { flujo().editar(i); });
        }
        // Los botones del marcador no se usan aquí: los dos de abajo se colocan a mano (fila de 608)
        nuevo_ = boton(raiz, "Café nuevo", Estilo::Primario, 40, 608, 312, 92, []() { flujo().cafe_nuevo(); }, F44);
        movil_ = boton(raiz, "Editar en el móvil", Estilo::Secundario, 368, 608, 312, 92,
                       []() { flujo().abrir(Paso::Movil); }, F40);
        break;
      case Paso::EditarCafe:
        accion(0, []() { flujo().ajusta(Campo::Dosis, -1); }, "Dosis -");
        accion(1, []() { flujo().ajusta(Campo::Dosis, 1); }, "Dosis +");
        accion(2, []() { flujo().ajusta(Campo::Ratio, -1); }, "Ratio -");
        accion(3, []() { flujo().ajusta(Campo::Ratio, 1); }, "Ratio +");
        accion(4, []() { flujo().ajusta(Campo::Temp, -1); }, "Temp. -");
        accion(5, []() { flujo().ajusta(Campo::Temp, 1); }, "Temp. +");
        break;
      default: break;
    }
  }

  void actualizar(const Flujo::Vista& v) override {
    std::string tit = v.titulo, gran, l1, l2;
    uint32_t cgran = col::BLANCO;
    switch (p_) {
      case Paso::Grano: case Paso::Molido:
        gran = v.peso_txt + " g"; l1 = v.estado; l2 = v.objetivo_txt; cgran = v.color ? v.color : col::BLANCO;
        break;
      case Paso::Taza:
        tit = "Taza"; l1 = v.taza_titulo; l2 = v.taza_pista; gran = v.peso_txt + " g";
        break;
      case Paso::Extraccion:
        gran = v.peso_txt + " g";
        l1 = v.t_txt + " s  ·  " + v.caudal_txt;
        l2 = v.stop_activo ? "STOP" : (v.stop_en_s >= 0 ? "STOP en " + v.faltan_txt : "Diana " + v.diana_txt);
        cgran = v.stop_activo ? col::BEBIDA : col::BLANCO;
        break;
      case Paso::Resultado:
        gran = v.veredicto; cgran = v.veredicto_color ? v.veredicto_color : col::BLANCO;
        l1 = v.cifras[0].valor + " g  ·  " + v.cifras[1].valor + " g  ·  " + v.cifras[2].valor + "  ·  " +
             v.cifras[3].valor + " s";
        l2 = v.consejo_txt;
        break;
      case Paso::Lavado: tit = "Lavado"; l1 = v.lavado_txt; break;
      case Paso::CalInicio: tit = "Calibrar molino"; l1 = "Eureka Mignon Zero 65"; break;
      case Paso::CalCero: tit = "Calibrar molino"; l1 = "Desde cero"; l2 = v.cal_paso; break;
      case Paso::CalGiro: tit = "Calibrar molino"; gran = ""; l1 = v.giro_titulo; l2 = v.giro_pista; break;
      case Paso::CalPurga: tit = "Calibrar molino"; l1 = "Muele y tira 2–3 g"; l2 = "Saca el café de la molienda anterior"; break;
      case Paso::CalFin: tit = v.cal_fin_titulo; l1 = v.cal_resumen; l2 = v.cal_fin_pista; break;
      case Paso::AltaTueste: tit = "Café nuevo · 1 de 3"; l1 = "¿Cómo es el tueste?"; l2 = v.alta_recetas[(int) v.edit_tueste]; break;
      case Paso::AltaSage: tit = "Café nuevo · 2 de 3"; l1 = "Pon la Sage a " + v.edit_temp_txt; l2 = v.alta_pista; break;
      case Paso::Cafes: tit = "Tu café"; break;
      case Paso::EditarCafe:
        tit = v.edit_nombre; l1 = v.edit_dosis_txt + " g  ·  " + v.edit_ratio_txt;
        l2 = v.edit_diana_txt + " s  ·  " + v.edit_temp_txt;
        break;
      case Paso::Movil: tit = "Editar en el móvil"; l1 = ctx().url; l2 = "(el QR llegará con su pantalla)"; break;
      case Paso::Sonidos: tit = "Sonidos"; l1 = "Pantalla de sonidos pendiente"; break;
      default: break;
    }
    if (v.perdida) {  // aviso de báscula (A1 / A2)
      l1 = v.perdida_titulo;
      l2 = v.perdida_l1 + "\n" + v.perdida_l2;
      gran = "";
    }
    texto(tit_, tit);
    texto(gran_, gran);
    color_texto(gran_, cgran);
    texto(l1_, l1);
    texto(l2_, l2);

    switch (p_) {
      case Paso::Grano: case Paso::Molido: case Paso::Taza:
        boton_ver(0, v.mano_visible && !v.perdida, v.mano_txt);
        break;
      case Paso::Extraccion:
        boton_ver(0, v.mano_visible && !v.perdida, v.mano_txt);
        boton_ver(1, v.perdida && !v.perdida_boton.empty(), v.perdida_boton);
        break;
      case Paso::Resultado:
        for (int i = 0; i < 4; i++) boton_ver(i, v.pregunta_sabor, nullptr);
        boton_ver(4, !v.pregunta_sabor, nullptr);
        break;
      case Paso::CalGiro: boton_ver(0, true, v.giro_boton); break;
      case Paso::CalFin: boton_ver(0, true, v.cal_fin_boton); break;
      case Paso::Cafes:
        for (int i = 0; i < Cafes::MAX; i++) {
          const bool hay = i < v.cafes_n;
          mostrar(fila_[i], hay);
          if (!hay) continue;
          const auto& k = v.cafes[i];
          texto(fila_nom_[i], k.nombre);
          texto(fila_det_[i], k.detalle);
          color_fondo(fila_[i], k.activo ? col::MOLIDO : col::SUPERFICIE);
          color_texto(fila_nom_[i], k.activo ? col::TEXTO_OSCURO : col::BLANCO);
          color_texto(fila_det_[i], k.activo ? col::TEXTO_OSCURO : (k.reciente ? col::BEBIDA : col::TEXTO3));
        }
        break;
      default:
        for (int i = 0; i < NSLOT; i++) if (visible_[i]) boton_ver(i, true, nullptr);
        break;
    }
  }

 private:
  void accion(int i, std::function<void()> f, const char* txt = nullptr) {
    al_pulsar(slot_[i], std::move(f));
    if (txt != nullptr) texto(boton_etiqueta(slot_[i]), txt);
    visible_[i] = true;
    if (p_ != Paso::Grano && p_ != Paso::Molido && p_ != Paso::Taza && p_ != Paso::Extraccion) mostrar(slot_[i], true);
  }
  void boton_ver(int i, bool ver, const std::string& txt) { boton_ver(i, ver, txt.c_str()); }
  void boton_ver(int i, bool ver, const char* txt) {
    if (slot_[i] == nullptr) return;
    mostrar(slot_[i], ver);
    if (ver && txt != nullptr) texto(boton_etiqueta(slot_[i]), txt);
  }

  Paso p_;
  lv_obj_t *tit_ = nullptr, *gran_ = nullptr, *l1_ = nullptr, *l2_ = nullptr;
  lv_obj_t* slot_[NSLOT] = {};
  bool visible_[NSLOT] = {};
  lv_obj_t *fila_[Cafes::MAX] = {}, *fila_nom_[Cafes::MAX] = {}, *fila_det_[Cafes::MAX] = {};
  lv_obj_t *nuevo_ = nullptr, *movil_ = nullptr;
};

}  // namespace

Pantalla* nueva_generica(Paso p) { return new PGenerica(p); }

}  // namespace espresso::ui
