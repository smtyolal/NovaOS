# Yapay Zeka Isletim Sistemi: mumkun mu, nasil olur? (arastirma notu)

## Kisa cevap
Evet, mumkun — ama "cekirdekte sinir agi calistiran OS" olarak DEGIL;
"yapay zekayi birinci sinif vatandas yapan OS" olarak. Yani: model calistirma ortami +
araci (agent) calisma zamani + dogal dil kabuk + anlamsal dosya sistemi + yetenek (capability)
guvenlik modeli. NovaOS'un su anki 32-bit egitim cekirdegi bunun TOHUMU olabilir; AI katmani
kullanici alaninda, kum havuzunda (sandbox) kosar — model ASLA ring0'da calismaz.

## Neden cekirdege gomulmez?
- Belirlenimsizlik + buyuk saldiri yuzeyi: agirliklar, tokenizer, surucu yigini ring0'da
  hata = tum sistem gider. Mikrocekirdek ilkesi: surucu ve modeller tasiyici (server) sureclerdir.
- Guncelleme: model haftada degisir, cekirdek yilda. Ayri yasam dongusu sart.
- Donanim: gercek hiz GPU/NPU suruculeri ister (Faz 8+); once ag yigini + kullanici modu sart (Faz 7).

## Olursa mimari nasil olurdu? (NovaOS-AI yol haritasi)
1. **Donanim katmani (Faz 6-8):** 64-bit long mode + PAE/NX, GPU/NPU surucu iskeleti, ag yigini,
   VFS + surec izolasyonu (ayri adres alanlari — su an tek adres alani var).
2. **Model calisma zamani (Faz 9):** kullanici-alani cikarim sunucusu (once kucuk on-device model,
   buyuk isler icin ag gecidi), istemci API'si: `ai.complete(prompt, budget)` syscall degil,
   IPC (asenkron, kotali, iptal edilebilir).
3. **Ajan cekirdegi (Faz 10):** planlayici + arac veriyolu (arac cagrilari imzali manifestoyla;
   dosya/ag/GUI erisimi yetenek jetonuyla), her eylem LOGLANIR + geri alinabilir (snapshot).
4. **Anlamsal sistem (Faz 11):** dosya+vektor dizin (icerikle bulma), dogal dil kabuk
   ("dunku loglardaki hatalari ozetle, yamayi hazirla, onayima sun"), otomasyon tarifleri.
5. **Guvenlik (her faz):** prompt enjeksiyonu = yeni zararli girdisi (arac ciktisi veri sayilir,
   talimat degil); veri sizintisi sinirlari (ozel dosyalar modele gitmez, politika motoru);
   model zehirlenmesi icin imzali agirlik + surum sabitleme; kullanici onayi kritik eylemlerde.

## Boyle olsaydi neler olurdu? (somut senaryolar)
- Kurulum: "ofis ortami kur" dersin; paketleri kurar, agi test eder, raporu Turkce yazar.
- Bakim: gece 03:00'te loglari tarar, heap firtinasi gorurse yamayi HAZIRLAR ama uygulamaz (onay).
- Erisilebilirlik: yasli/kullanim zorlugu olan kullanici konusarak yonetir.
- Kurumsal: politika ("musteri verisi disari cikmaz") cekirdek duzeyinde ZORLANIR, sozde kalmaz.
- Riskler: asiri guven (ajan hatasini kullanici gormez), tedarik zinciri (model kaynagi),
  determinizm kaybi (test edilebilirlik duser) -> cozum: her ajan eylemi kayit + tekrar oynatma.

## NovaOS'ta bugunden atilacak temeller
- Yetenek tabanli tasarim: auth.cpp'daki deny-by-default su an dosya icin; Faz 7'de syscall'lara tasinir.
- Her eylem loglanir (logger.cpp) + geri alinabilirlik -> ajan denetiminin cekirdegi.
- IPC + kota + iptal edilebilir is: scheduler (Faz 5) buna gore yazilmali (oncelik + butce).
- Politika motoru icin kural dili (sade, denetlenebilir) — LLM degil, deterministik filtre.
