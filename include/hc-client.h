/*
 * Horton Cam mag – egy telefon kapcsolata: párosítás (QR), felderítés, titkosított kapcsolat,
 * vezérlés és dekódolás. Ezt használja az OBS-plugin és a Horton Cam Desktop is.
 * SPDX-License-Identifier: GPL-2.0-or-later
 *
 * Szálak: a kapcsolat saját szálon fut; a visszahívások EZEN a szálon érkeznek
 * (a gazdaprogram dolga a saját felületi szálára továbbítani, ha kell).
 */
#pragma once

#include "hc-decoder.h"
#include "hc-identity.h"

#include <stdbool.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define HC_VIEW_AUTO (-1)
#define HC_MAX_CAMS 12

/* Mihez kapcsolódjunk és milyen képet kérjünk. Használat előtt memset 0 (összehasonlítás bájtonként). */
struct hc_client_settings {
	bool paired;
	uint8_t fp[32]; /* a párosított telefon tanúsítványának ujjlenyomata */
	char id_hex[17];
	char name[64];
	bool manual_valid;
	char manual_ip[46]; /* ugyanakkora, mint hc_mdns_hit.ip */
	uint16_t manual_port;
	int width, height, fps, bitrate_mbps; /* width = height = 0: a kamera legnagyobb mérete */
	char codec[8];                         /* "h265" vagy "h264" */
	bool audio;                            /* kérjük a telefon hangját (ha a telefonon be van kapcsolva) */
};

/* Képirány, kamera, fény: a telefon a gazda, a gazdaprogramban állított érték változtatási kérés.
 * Használat előtt memset 0 (összehasonlítás bájtonként). */
struct hc_view {
	int mode; /* HC_VIEW_AUTO, 0, 90, 180, 270 */
	bool flip_h;
	bool flip_v;
	char camera[16]; /* "" = a telefon döntse el */
	bool light;      /* LED (hátlapi) vagy képernyő-fény (előlapi) */
	int light_level; /* 0 = legerősebb */
};

/* Képbeállítások (telefon-app 0.6+). A telefon a gazda és ő tárolja őket; a gép csak változtatást kér.
 * ev10: expozíciókorrekció EV tizedekben (pl. 7 = +0,7 EV). Használat előtt memset 0. */
struct hc_image {
	int ev10;
	bool ae_lock;
	bool awb_lock;
	bool focus_lock;
	bool stabilization;
};

/* Mit tud a telefon épp kiválasztott kamerája. known = false: régi telefon-app, vagy még nem jött adat. */
struct hc_image_caps {
	bool known;
	int ev_min10, ev_max10; /* 0..0: az expozíció nem állítható */
	int ev_step100;         /* egy lépés EV-ben, századokban (pl. 33 = 1/3 EV) */
	bool ae_lock;
	bool awb_lock;
	bool focus_lock;
	bool stabilization;
};

struct hc_cam {
	char id[16];
	char label[96];
};

/* Állapot a felülethez (pillanatkép). */
struct hc_client_info {
	bool paired;
	char name[64];
	char thermal_text[128]; /* üres, ha nincs mit mutatni */
	int light_max;
	char light_kind[16]; /* "led", "screen", "none" vagy "" (még ismeretlen) */
	struct hc_cam cams[HC_MAX_CAMS];
	int cam_count;
	bool in_use_elsewhere; /* ugyanezt a telefont egy másik forrás (kliens) már használja */
	bool connected;        /* él a titkosított kapcsolat a telefonnal */
	bool phone_busy;       /* a telefon most egy másik programnak (gépnek) közvetít */
};

struct hc_client_callbacks {
	void *ctx;
	/* Dekódolt képkocka. */
	void (*frame)(void *ctx, const struct hc_frame *f);
	/* Párosító QR-kód megjelenítése. Az url TITKOT tartalmaz: ne tárold, ne naplózd. */
	void (*qr_show)(void *ctx, const char *url);
	/* A QR-kód eltüntetése; was_showing: épp látszott-e. */
	void (*qr_hide)(void *ctx, bool was_showing);
	/* A kép törlése (pl. hővédelmi szünet, ne egy befagyott kép látsszon). */
	void (*clear)(void *ctx);
	/* Sikeres párosítás: a gazdaprogram mentse el (ujjlenyomat + név). */
	void (*paired)(void *ctx, const uint8_t fp[32], const char *name);
	/* A telefon által jelentett beállítás: a gazdaprogram mentse el (ne küldje vissza). */
	void (*view_from_phone)(void *ctx, const struct hc_view *v);
	/* Fordítás kulcs alapján (pl. "HortonCam.Thermal2"); NULL esetén a kulcs látszik. */
	const char *(*text)(void *ctx, const char *key);
	/* Dekódolt hang (csak ha settings.audio és a telefonon be van kapcsolva). */
	void (*audio)(void *ctx, const struct hc_audio *a);
};

typedef struct hc_client hc_client;

/* app: a HELLO-ban küldött név (pl. "horton-cam-obs 0.1.0"). pair_request: azonnal QR-kód (új forrás). */
hc_client *hc_client_create(const struct hc_identity *id, const char *app, const struct hc_client_callbacks *cb,
			    bool pair_request);
/* Leállítja a szálat (megvárja), majd felszabadít. */
void hc_client_destroy(hc_client *c);

/* Új beállítások; ha változtak (vagy még nem fut), a kapcsolat újraindul. */
void hc_client_update(hc_client *c, const struct hc_client_settings *st);
/* A gazdaprogramban állított képirány/kamera/fény. Első hívás: kezdőérték; később: elküldjük a telefonnak. */
void hc_client_set_view(hc_client *c, const struct hc_view *v);
/* Készenlét: senki nem nézi a képet (pl. egy app sem használja a virtuális kamerát), a telefon kamerája és
 * enkódere álljon le; a kapcsolat megmarad, false-ra ~1 mp alatt indul újra a kép. Régi telefon-app nem ismeri. */
void hc_client_set_idle(hc_client *c, bool idle);
/* Képbeállítás kérése a telefontól (a felhasználó a gépen állította). Régi telefon-app figyelmen kívül hagyja. */
void hc_client_set_image(hc_client *c, const struct hc_image *img);
/* A telefon által utoljára jelentett képbeállítás és a kamera képességei (bármelyik lehet NULL). */
void hc_client_get_image(hc_client *c, struct hc_image *img, struct hc_image_caps *caps);
/* Párosítás indítása (QR-kód 5 percre). */
void hc_client_request_pairing(hc_client *c);

void hc_client_get_info(hc_client *c, struct hc_client_info *out);
/* A kirajzoláshoz: a telefon által jelentett tényleges forgatás és tükrözés. */
void hc_client_render_view(hc_client *c, long *rot, bool *flip_h, bool *flip_v);

/* Segéd: érvényes képirány-mód. */
bool hc_view_mode_valid(long long m);
/* Segéd: érvényes kamera-azonosító (csak számjegy, < 16 karakter). */
bool hc_cam_id_valid(const char *s);

#ifdef __cplusplus
}
#endif
