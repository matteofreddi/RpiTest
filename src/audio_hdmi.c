//
// audio_hdmi.c — audio PCM sull'uscita HDMI via interfaccia MAI del VideoCore IV
//
// Il firmware (start.elf) ha già acceso il link HDMI in modalità video:
// qui si aggiungono solo l'audio infoframe, la clock regeneration (N/CTS)
// e il flusso di subframe IEC958 scritti nel FIFO MAI.
//
// Offset dei registri: driver Linux vc4 (vc4_regs.h) e Circle
// (hdmisoundbasedevice.cpp), variante BCM2835.
//
// Richiede hdmi_drive=2 in config.txt (modalità HDMI, non DVI).
//
#include "audio_hdmi.h"

// --- blocco "HDMI" (0x20902000) ---
#define HDMI_MAI_CHANNEL_MAP     (HDMI_BASE + 0x090u)
#define HDMI_MAI_CONFIG          (HDMI_BASE + 0x094u)
#define HDMI_AUDIO_PACKET_CONFIG (HDMI_BASE + 0x09Cu)
#define HDMI_RAM_PACKET_CONFIG   (HDMI_BASE + 0x0A0u)
#define HDMI_RAM_PACKET_STATUS   (HDMI_BASE + 0x0A4u)
#define HDMI_CRP_CONFIG          (HDMI_BASE + 0x0A8u)
#define HDMI_CTS_0               (HDMI_BASE + 0x0ACu)
#define HDMI_CTS_1               (HDMI_BASE + 0x0B0u)
#define HDMI_TX_PHY_CTL_0        (HDMI_BASE + 0x2C4u)
#define HDMI_RAM_PACKET_AUDIO(n) (HDMI_BASE + 0x490u + 4u * (n))  // slot tipo 0x84

// --- blocco "HD" (0x20808000) ---
#define HD_MAI_CTL               (HD_BASE + 0x14u)
#define HD_MAI_THR               (HD_BASE + 0x18u)
#define HD_MAI_FMT               (HD_BASE + 0x1Cu)
#define HD_MAI_DATA              (HD_BASE + 0x20u)
#define HD_MAI_SMP               (HD_BASE + 0x2Cu)

// bit di HD_MAI_CTL
#define MAI_CTL_RESET       (1u << 0)
#define MAI_CTL_ERRF        (1u << 1)
#define MAI_CTL_ERRE        (1u << 2)
#define MAI_CTL_ENABLE      (1u << 3)
#define MAI_CTL_CHNUM_SHIFT 4
#define MAI_CTL_FLUSH       (1u << 9)
#define MAI_CTL_FULL        (1u << 11)
#define MAI_CTL_WHOLSMP     (1u << 12)
#define MAI_CTL_CHALIGN     (1u << 13)
#define MAI_CTL_DLATE       (1u << 15)

// altri bit/campi
#define MAI_CONFIG_BIT_REVERSE     (1u << 26)
#define MAI_CONFIG_FORMAT_REVERSE  (1u << 27)
#define APC_ZERO_DATA_ON_FLAT      (1u << 29)
#define APC_ZERO_DATA_ON_INACTIVE  (1u << 24)
#define APC_B_FRAME_SHIFT          10
#define RPC_ENABLE                 (1u << 16)
#define RPC_AUDIO_ID               (1u << 4)   // packet RAM slot del tipo 0x84
#define CRP_EXTERNAL_CTS_EN        (1u << 24)
#define TXPHY_RNG_PWRDN            (1u << 25)
#define MAI_FMT_PCM                (2u << 16)
#define MAI_SMP_N_SHIFT            8
#define MAI_SMP_N_MAX              0xFFFFFFu
#define MAI_SMP_M_MAX              0x100u

// preambolo "B" (inizio blocco da 192 frame) nel nibble basso del subframe
#define IEC958_B_PREAMBLE   0x0Fu

// Channel status IEC958 (consumer, PCM, 24 bit, 48 kHz)
static const u8 iec958_status[5] = { 0x04, 0x00, 0x00, 0x02, 0xDB };

static u32 subframe_idx;   // 0..383 (192 frame x 2 canali)

// ---------------------------------------------------------------------------

// HSM clock (sorgente dell'interfaccia MAI): PLLD 500 MHz / CM_HSMDIV,
// divisore a virgola fissa 4.8 dentro un campo 12.12.
static u32 get_hsm_clock(void)
{
    u32 div = (mmio_read(CM_HSMDIV) >> 4) & 0xFFFu;
    if (div == 0)
        return 0;
    return (u32)(((u64)500000000u << 8) / div);
}

// Pixel clock corrente: PLLH (osc 19.2 MHz) / divisore di canale PIX / 10.
//
// Il divisore di canale NON e' sempre 1: a bassa risoluzione il firmware
// tiene il VCO alto e divide di piu' (es. 576p50 -> PLLH 1080 MHz, PIX 4,
// /10 = 27 MHz), mentre a 1080p50 usa PIX 1 (1485 MHz /10 = 148.5 MHz).
// Ignorarlo darebbe un CTS sbagliato e audio HDMI fuori frequenza.
static u32 get_pixel_clock(void)
{
    u32 ctrl = mmio_read(A2W_PLLH_CTRLR);
    u32 frac = mmio_read(A2W_PLLH_FRACR) & 0xFFFFFu;
    u32 ndiv = ctrl & 0x3FFu;
    u32 pdiv = (ctrl >> 12) & 0x7u;

    if (mmio_read(A2W_PLLH_ANA1) & (1u << 11)) {   // FB pre-divider x2
        ndiv *= 2;
        frac *= 2;
    }
    if (pdiv == 0)
        return 0;

    u32 pixdiv = mmio_read(A2W_PLLH_PIX) & 0xFFu;
    if (pixdiv == 0)
        pixdiv = 256u;                             // CLK_DIVIDER_MAX_AT_ZERO

    u64 rate = (u64)19200000u * (((u64)ndiv << 20) + frac);
    rate /= pdiv;
    rate >>= 20;
    return (u32)(rate / pixdiv / 10u);
}

// Migliore approssimazione razionale N/M di clock/fs con M <= 256:
// il campo M è piccolo, la ricerca esaustiva è esatta e immediata.
static void best_rational(u32 clock, u32 fs, u32 *best_n, u32 *best_m)
{
    u32 bn = clock / fs, bm = 1;
    u64 berr = (u64)clock - (u64)bn * fs;   // errore * m, con m=1

    for (u32 m = 2; m <= MAI_SMP_M_MAX; m++) {
        u64 target = (u64)clock * m;
        u64 n = (target + fs / 2) / fs;
        if (n > MAI_SMP_N_MAX)
            break;
        u64 err = target > n * fs ? target - n * fs : n * fs - target;
        // confronta err/m con berr/bm senza divisioni
        if (err * bm < berr * m) {
            bn = (u32)n;
            bm = m;
            berr = err;
        }
        if (err == 0)
            break;
    }
    *best_n = bn;
    *best_m = bm;
}

static u32 mai_sample_rate_code(u32 fs)
{
    static const u32 rates[] = {
        8000, 11025, 12000, 16000, 22050, 24000, 32000, 44100,
        48000, 64000, 88200, 96000, 128000, 176400, 192000, 0
    };
    for (u32 i = 0; rates[i]; i++)
        if (rates[i] == fs)
            return i + 1;
    return 0;   // not indicated
}

static int wait_ram_packet_status(u32 mask, int set)
{
    for (u32 t = 0; t < 100000; t++) {
        u32 v = mmio_read(HDMI_RAM_PACKET_STATUS) & mask;
        if (set ? v : !v)
            return 1;
        usleep(10);
    }
    return 0;
}

// Audio infoframe CEA-861 (tipo 0x84): 2 canali PCM, il resto "refer to
// stream header". Checksum: 0x84+0x01+0x0A+0x70+0x01 = 0x100 -> 0.
static int set_audio_infoframe(void)
{
    mmio_write(HDMI_RAM_PACKET_CONFIG,
               mmio_read(HDMI_RAM_PACKET_CONFIG) & ~RPC_AUDIO_ID);
    if (!wait_ram_packet_status(RPC_AUDIO_ID, 0))
        return 0;

    mmio_write(HDMI_RAM_PACKET_AUDIO(0), 0x000A0184u);  // tipo, versione, lunghezza
    mmio_write(HDMI_RAM_PACKET_AUDIO(1), 0x00000170u);  // checksum, CC=1 (2 canali)
    for (u32 n = 2; n <= 8; n++)
        mmio_write(HDMI_RAM_PACKET_AUDIO(n), 0);

    mmio_write(HDMI_RAM_PACKET_CONFIG,
               mmio_read(HDMI_RAM_PACKET_CONFIG) | RPC_AUDIO_ID);
    return wait_ram_packet_status(RPC_AUDIO_ID, 1);
}

int hdmi_audio_init(u32 sample_rate)
{
    // senza packet RAM attiva il display è in DVI: niente audio
    if (!(mmio_read(HDMI_RAM_PACKET_CONFIG) & RPC_ENABLE))
        return 0;

    u32 hsm = get_hsm_clock();
    u32 pix = get_pixel_clock();
    if (hsm == 0 || pix == 0)
        return 0;

    u32 n, m;
    best_rational(hsm, sample_rate, &n, &m);

    // clock regeneration HDMI: N = 128*fs/1000, CTS = pixclk*N/(128*fs)
    u32 crp_n = sample_rate * 128u / 1000u;
    u32 cts = (u32)(((u64)pix * crp_n) / ((u64)sample_rate * 128u));

    mmio_write(HD_MAI_CTL, MAI_CTL_RESET | MAI_CTL_FLUSH | MAI_CTL_DLATE |
                           MAI_CTL_ERRE | MAI_CTL_ERRF);
    mmio_write(HD_MAI_SMP, (n << MAI_SMP_N_SHIFT) | (m - 1u));
    mmio_write(HD_MAI_FMT, (mai_sample_rate_code(sample_rate) << 8) | MAI_FMT_PCM);
    mmio_write(HD_MAI_THR, 0x10101010u);
    mmio_write(HDMI_MAI_CONFIG,
               MAI_CONFIG_BIT_REVERSE | MAI_CONFIG_FORMAT_REVERSE | 0x3u);
    mmio_write(HDMI_MAI_CHANNEL_MAP, 0x08u);   // ch0->slot0, ch1->slot1
    mmio_write(HDMI_AUDIO_PACKET_CONFIG,
               APC_ZERO_DATA_ON_FLAT | APC_ZERO_DATA_ON_INACTIVE |
               (IEC958_B_PREAMBLE << APC_B_FRAME_SHIFT) | 0x3u);
    mmio_write(HDMI_CRP_CONFIG, CRP_EXTERNAL_CTS_EN | crp_n);
    mmio_write(HDMI_CTS_0, cts);
    mmio_write(HDMI_CTS_1, cts);

    if (!set_audio_infoframe())
        return 0;

    // accendi il ring oscillator del PHY TX e abilita il MAI (2 canali)
    mmio_write(HDMI_TX_PHY_CTL_0,
               mmio_read(HDMI_TX_PHY_CTL_0) & ~TXPHY_RNG_PWRDN);
    mmio_write(HD_MAI_CTL, (2u << MAI_CTL_CHNUM_SHIFT) |
                           MAI_CTL_WHOLSMP | MAI_CTL_CHALIGN | MAI_CTL_ENABLE);

    subframe_idx = 0;
    return 1;
}

static u32 parity32(u32 v)
{
    v ^= v >> 16;
    v ^= v >> 8;
    v ^= v >> 4;
    v ^= v >> 2;
    v ^= v >> 1;
    return v & 1u;
}

// Subframe IEC958: campione 24 bit in [27:4], channel status al bit 30,
// parità pari al bit 31, preambolo B nel nibble basso sul frame 0.
static u32 iec958_subframe(s32 sample24, u32 frame)
{
    u32 sub = ((u32)sample24 & 0xFFFFFFu) << 4;

    if (frame < 40u && (iec958_status[frame / 8u] & (1u << (frame % 8u))))
        sub |= 1u << 30;
    if (parity32(sub))
        sub |= 1u << 31;
    if (frame == 0)
        sub |= IEC958_B_PREAMBLE;

    return sub;
}

void hdmi_audio_write_frame(s16 left, s16 right)
{
    u32 frame = subframe_idx >> 1;

    while (mmio_read(HD_MAI_CTL) & MAI_CTL_FULL)
        ;
    mmio_write(HD_MAI_DATA, iec958_subframe((s32)left << 8, frame));
    while (mmio_read(HD_MAI_CTL) & MAI_CTL_FULL)
        ;
    mmio_write(HD_MAI_DATA, iec958_subframe((s32)right << 8, frame));

    subframe_idx += 2;
    if (subframe_idx == 384u)
        subframe_idx = 0;
}
