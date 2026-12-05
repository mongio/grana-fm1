/* SPDX-License-Identifier: GPL-3.0-only */
/* Bulk-only transfers adapted from PHREAK usbstick.c (a5b32b3). Hub enumeration stays with Mic Lab. */
static uint8_t disk_mode, disk_addr, disk_mps;
static uint32_t disk_session;
static volatile uint8_t disk_online;
enum { US_DEVCTL = 15, US_TXTYPE = 24, US_RXTYPE = 26, US_RXCOUNT2 = 23, US_EOUT = 1, US_EIN = 2 };
#define US_NAME 24u                       /* characters kept of a name */
#define US_DIRS 24u

static uint8_t us_txb[64] __attribute__((aligned(4)));
static uint8_t us_rxb[64 + 4] __attribute__((aligned(4)));
#ifndef USB_WORK
#define USB_WORK
#endif
/* 1.9.4: in the spare SRAM after the flash routines (GRANA + Bluetooth's RAM is full) */
static uint8_t us_sec[512] __attribute__((aligned(4))) USB_WORK;
static uint8_t us_buf[64], us_cbw[32];
static uint32_t us_bin, us_bout, us_lba = ~0u, us_tag, us_root;
static uint32_t us_spc, us_fat, us_data;  /* FAT32: sectors a cluster, the FAT's and the data's first sector */
static const char *us_err;
static uint32_t us_le(const uint8_t *p, uint32_t n)   /* little-endian, n bytes */
{
    uint32_t v = 0;
    while (n--)
        v = v << 8 | p[n];
    return v;
}

static int us_fail(const char *e)
{
    us_err = e;
    return -1;
}

/* wait for a set bit (or a cleared one, clr) of an SIE register; stall / error bits fail */
static int us_poll(uint32_t reg, uint32_t set, uint32_t clr, uint32_t bad)
{
    uint32_t t = fm1_ticks(), r;
    for (;;) {
        fm1_wdt_feed();
        r = sie_rd(reg);
        if (r & bad) {
            sie_wr(reg, 0);
            return us_fail("NO ANSWER");
        }
        if ((r & set) || (clr && !(r & clr)))
            return 0;
        if (fm1_ticks() - t > 40u * 1000u * FM1_TICKS_PER_US)
            return us_fail("TIMEOUT");
    }
}

static int us_bulk_out(const uint8_t *p, uint32_t n)
{
    uint32_t k;
    for (; n; p += k, n -= k) {
        k = n < 64u ? n : 64u;
        memcpy(us_txb, p, k);
        sie_wr(S_INDEX, US_EOUT);
        sie_wr(US_TXTYPE, 0x20u | us_bout);                /* bulk, the stick's endpoint */
        fm1_usb_ep_send(US_EOUT, us_txb, k);
        sie_wr(S_TXCSR1, 1);
        if (us_poll(S_TXCSR1, 0, 1, 0x24u))                /* RxStall, Error */
            return -1;
    }
    return 0;
}

/* up to n bytes in: the count read, or -1 (a stall: the endpoint cleared, -2) */
static int us_bulk_in(uint8_t *d, uint32_t n)
{
    uint32_t got = 0, k;
    /* The timer leaves all bulk endpoints to the foreground in disk mode. */
    sie_wr(S_INDEX, US_EIN);
    sie_wr(US_RXTYPE, 0x20u | us_bin);
    while (got < n) {
        sie_wr(S_RXCSR1, 0x20);                            /* ReqPkt */
        if (us_poll(S_RXCSR1, 1, 0, 0x44u)) {              /* RxStall, Error */
            uh_ctl(disk_addr, 0x02u, 1, 0, us_bin | 0x80u, 0, 0, disk_mps);     /* CLEAR_FEATURE ENDPOINT_HALT */
            sie_wr(S_INDEX, US_EIN);
            sie_wr(S_RXCSR1, 0x80);                        /* the toggle back to DATA0 */
            return -2;
        }
        k = sie_rd(S_RXCOUNT1) | sie_rd(US_RXCOUNT2) << 8;
        fm1_usb_rx_sync();
        if (k > 64 || k > n - got) { sie_wr(S_RXCSR1,0x10); return -1; }
        memcpy(d + got, us_rxb, k);
        sie_wr(S_RXCSR1, 0x10);                            /* the packet taken */
        got += k;
        if (k < 64u)
            break;
    }
    return (int)got;
}

/* a SCSI command, its data (if any) in: bulk-only transport (CBW, data, CSW). 0, 1 the stick refused it, -1 */
static int us_scsi(const uint8_t *cdb, uint32_t clen, uint8_t *d, uint32_t n)
{
    uint8_t *c = us_cbw;
    memset(c, 0, 31);
    memcpy(c, "USBC", 4);
    us_tag++;
    memcpy(c + 4, &us_tag, 4);
    memcpy(c + 8, &n, 4);
    c[12] = n ? 0x80u : 0;
    c[14] = (uint8_t)clen;
    memcpy(c + 15, cdb, clen);
    if (us_bulk_out(c, 31))
        return -1;
    int actual = n ? us_bulk_in(d, n) : 0;
    if (actual == -1) return -1;
    if (us_bulk_in(c, 13) != 13 && us_bulk_in(c, 13) != 13)  /* the CSW (again after a stall) */
        return -1;
    if (!memcmp(c, "USBS", 4) && us_le(c + 4, 4) == us_tag && !us_le(c + 8, 4) && !c[12] && actual == (int)n)
        return 0;
    us_err = "STICK ERROR";
    return 1;                                              /* (the command went through; the stick said no) */
}

/* Read consecutive logical sectors with one Bulk-Only command. */
static int disk_read_sectors(uint32_t lba, unsigned count, uint8_t *dst)
{
#ifdef US_TEST_READ
    for (unsigned i=0;i<count;++i)
        if (US_TEST_READ(lba+i,dst+512*i)) return us_fail("READ ERROR");
    return 0;
#else
    uint8_t cdb[10]={0x28,0,(uint8_t)(lba>>24),(uint8_t)(lba>>16),(uint8_t)(lba>>8),
                     (uint8_t)lba,0,0,(uint8_t)count,0};
    return us_scsi(cdb,10,dst,count*512u) ? -1 : 0;
#endif
}
static int us_read(uint32_t lba)
{
    if (lba==us_lba) return 0;
    us_lba=~0u;
    if (disk_read_sectors(lba,1,us_sec)) return -1;
    us_lba = lba;
    return 0;
}

static uint32_t fat16, root_sector, root_sectors, cluster_limit;
static int disk_config(const uint8_t *d, uint32_t len)
{
    uint32_t match = 0;
    us_bin = us_bout = 0;
    for (uint32_t i = 0; i + 2 <= len;) {
        const uint8_t *p = d + i;
        if (p[0] < 2 || p[0] > len - i) return 0;
        if (p[1] == 4 && p[0] >= 9) {
            if (match && us_bin && us_bout) break;
            match = !p[3] && p[5] == 8 && p[6] == 6 && p[7] == 0x50;
            us_bin = us_bout = 0;
        } else if (match && p[1] == 5 && p[0] >= 7 && (p[3] & 3) == 2 && us_le(p+4,2) == 64) {
            if (p[2] & 128) us_bin = p[2] & 15; else us_bout = p[2] & 15;
        }
        i += p[0];
    }
    return us_bin && us_bout;
}
static int disk_volume(void)
{
    uint32_t base = 0;
    if (us_read(0)) return -1;
    if (us_le(us_sec+11,2) != 512 || !us_sec[13] || !us_sec[16]) {
        base = us_le(us_sec+454,4);
        if (!base || us_read(base)) return us_fail("PARTIZIONE?");
    }
    uint32_t total = us_le(us_sec+19,2), reserved = us_le(us_sec+14,2), fats = us_sec[16];
    uint32_t size = us_le(us_sec+22,2);
    fat16 = size != 0;
    if (!size) size = us_le(us_sec+36,4);
    if (!total) total = us_le(us_sec+32,4);
    us_spc = us_sec[13];
    root_sectors = (us_le(us_sec+17,2) + 15u) / 16u;
    if (us_le(us_sec+11,2) != 512 || !us_spc || (us_spc & (us_spc-1)) || !reserved ||
        !fats || fats > 4 || total > ~base || reserved + root_sectors >= total ||
        !size || size > (total-reserved-root_sectors)/fats) return us_fail("SERVE FAT16/32");
    us_fat = base + reserved;
    root_sector = us_fat + fats * size;
    us_data = root_sector + root_sectors;
    cluster_limit = 2u + (total - (us_data-base))/us_spc;
    if (cluster_limit < 4087 || (fat16 && cluster_limit > 65526) ||
        cluster_limit > size * (fat16 ? 256ull : 128ull)) return us_fail("SERVE FAT16/32");
    us_root = fat16 ? 0 : us_le(us_sec+44,4);
    return 0;
}
static int disk_mount(void)
{
    uint8_t inquiry[6] = {0x12,0,0,0,36,0}, ready[6] = {0}, sense[6] = {3,0,0,0,18,0};
    us_err = "LETTURA USB"; us_lba = ~0u;
    sie_wr(S_FADDR,disk_addr);
    fm1_usb_ep_txbuf(US_EOUT,us_txb); fm1_usb_ep_rxbuf(US_EIN,us_rxb);
    sie_wr(S_INDEX,US_EOUT); sie_wr(S_TXMAXP,255); sie_wr(S_TXCSR1,0x48); sie_wr(S_TXCSR2,0x20);
    sie_wr(S_INDEX,US_EIN); sie_wr(S_RXMAXP,255); sie_wr(S_RXCSR1,0x90); sie_wr(S_RXCSR2,0);
    fm1_usb_ep_enable((1u<<US_EIN)|(1u<<US_EOUT));
    if (us_scsi(inquiry,6,us_buf,36)<0) return -1;
    for (unsigned i=0; i<30; ++i) {
        if (!us_scsi(ready,6,0,0)) {
            uint8_t capacity[10]={0x25};
            if (us_scsi(capacity,10,us_buf,8) || memcmp(us_buf+4,"\x00\x00\x02\x00",4))
                return us_fail("SERVONO SETTORI 512");
            return disk_volume();
        }
        us_scsi(sense,6,us_buf,18); uh_wait(80);
    }
    return us_fail("SD NON PRONTA");
}
static uint32_t disk_next(uint32_t c)
{
    unsigned width = fat16 ? 2 : 4;
    if (c < 2 || c >= cluster_limit || us_read(us_fat+c/(512/width))) return 0;
    return us_le(us_sec+(c%(512/width))*width,width) & (fat16 ? 0xffffu : 0x0fffffffu);
}
static uint32_t disk_lba(uint32_t c) { return us_data+(c-2)*us_spc; }
