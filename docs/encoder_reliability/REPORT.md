# MazeBot Enkoder ve Motor Güvenilirlik Raporu

**Donanım:** Arduino Uno · L298N Sürücü · 2× 6V TT DC Motor · 2× LM393 Optik Enkoder (20 yarık) · 8× AA Pil  
**Test Kapsamı:** 9 farklı oturumda **144 hareketli çift-motor denemesi** (havada ve zeminde) ile **6 durma (stall) testi** (30 Kasım – 10 Aralık 2026)  
**Ham Veriler ve Kodlar:** [data/](data/) · [Test Firmware (`ENC_CAL_V3`)](../../firmware/encoder_diag/src/main.cpp) · [PDF Sürümü](MazeBot_Encoder_Motor_Reliability_Report.pdf)

---

## Yönetici Özeti

**Sonuç:** Mevcut **8× AA pil + L298N + TT motor + optik enkoder** kurulumu, **sabit PWM-hız modellemesi ve yalnızca enkodere dayalı sürüş için güvenilir değildir**. Son doğrulama testinde uygulanan **sertleştirilmiş 5000 µs yazılım koruması**, dururken sahte saymayı ve ileri yöndeki +%28'lik çift sayma şişirmesini başarıyla temizlemiştir; ancak **geri yöndeki mekanik şaft boşluğundan kaynaklanan >%90 optik körlük, pil dalgalanmaları, gerilim çökmesi ve oturum bazlı kopmalar** yazılımla giderilememektedir.

| Sorun | Ölçülen Veri | Sisteme Etkisi |
|---|---|---|
| **1. Kanal Kopmaları ve Körlük** | **9 oturumun 5'inde (%56)** tam kanal kopması (4 oturum) veya **>%90 optik körlük** (144 denemenin 87'si sağlıklı). | Odometri sessizce bozulur, enkoder tabanlı PID kontrolden çıkar. |
| **2. Zemin Yükü ve Pil** | Havadan zemine geçişte **-%24 ile -%50** hız kaybı; 25 dk pil dinlendirmede hızda **%58 sıçrama**. | Havada veya taze pille çıkarılan hiçbir model sahada tutmaz. |
| **3. Gerilim Çökmesi** | İkinci motor devreye girdiğinde ilk motor aynı PWM'de **-%30 ile -%49** yavaşladı. | Bir tekerin hızı, diğer motorun o anki akım çekişine bağlıdır. |
| **4. Kayıklık ve Durma Hatası** | Basit 5000 µs filtrede dururken **353 sahte yarık (~3,5 m)** sayıldı; Sol sensör 45 sn'de **-%31,2 → +%6,5** işaret değiştirdi. | Basit debounce tek başına durma gürültüsünü ve kayıklığı çözmez. |
| **5. Sertleştirilmiş 5000 µs Yazılım (Son Test)** | İleri yönde **1.353 sahte kenarı** eleyip durma hatasını **0/0** yaptı; fakat geri yönde şaft kayması Sol'u **%94–%99 HIGH** körlüğe soktu. | En iyi yazılım bile plastik şaft boşluğunu ve pil düşüşünü çözemez. |

---

## 1. Sensör Kanal Kopmaları ve Körlük

![9 Oturumda Enkoder Kanal Güvenilirliği](plots/fig1_tr_kanal_kopmalari.png)

Toplam **9 oturumun 5'inde (%56)** ciddi kanal kaybı yaşandı: 4 oturumda kanallar tamamen sıfıra düştü (Sağ sensör 47 deneme boyunca 0 verdikten sonra fiziksel temasla sonraki 34 denemede sorunsuz çalıştı), 9. oturumda ise Sol sensör 5 geri denemede **%90'ın üzerinde yarık kaybetti**. Bu tablo sorunun rastgele yazılım hatası değil fiziksel bağlantı, besleme ve mekanik hizalama kaynaklı olduğunu gösterir.

---

## 2. Zemin Yükü, Pil Dalgalanması ve Gerilim Çökmesi

![Pil ve Zemin Hız Değişimi ile Çift Motor Gerilim Çökmesi](plots/fig2_tr_yuk_pil_gerilim.png)

- **Havada kalibrasyon zeminde geçersiz:** 2,0–2,5 saniyelik kararlı zemin sürüşlerinde hız, havadaki ölçüme göre dinlenmiş pille **-%24 ile -%36**, yorgun pille **-%49,6** düştü.
- **AA pil dinlenme etkisi:** Aynı zeminde ve aynı PWM +100 komutunda, pillerin sadece 25 dakika dinlendirilmesi hızı **+%58** artırdı (1.300 → 2.053 yarık/dk).
- **Motorlar arası çapraz etki:** Tek motor çalışırken ikinci motorun aynı PWM ile açılması, paylaşılan AA pil gerilimini çökerterek ilk motoru **-%30 ile -%49** yavaşlattı.

---

## 3. Çift Sayma (Sıçrama) ve Fiziksel Optik Kayıklık

![Ham Sensör Sıçramaları ve Optik Disk Hizalama Testi](plots/fig3_tr_bounce_hizalama.png)

Kontrollü A/B filtresi (500 µs ve 5000 µs) ile doğrudan pin ölçümleri, çift saymanın iki ayrı kök nedenini ortaya çıkardı:

- **Yoğun mikro-saniye sıçramaları:** LM393 karşılaştırıcıları **16–20 µs** aralıklarla gürültü üretti. Ham yükselen kenarların Sağda **%34,2'si** (802/2.346), Solda **%20,5'i** (398/1.945) 5 ms'den kısa sahte sıçramalardı.
- **Basit filtre sadece ortalanmış sensörü kurtardı:** Filtreyi 500 µs'den **5000 µs**'ye çıkarmak Sağ kanaldaki dalgalanmayı (CV) **%14,9 → %10,9** seviyesine indirdi; ancak Sol kanal **%18,3** ile hâlâ gürültülü kaldı.
- **Sol disk fiziksel olarak kayık:** Pin HIGH görev oranı Sağda ideale çok yakın (**%47,6**), Solda ise yalnızca **%23,7** ölçüldü. Optik yarıktan kayık geçen disk, 5 ms üstünde bile yarık atlamaya ve düzensiz tetiklenmeye devam ediyor.

---

## 4. Basit 5000 µs Zemin Taraması ve Dururken Sahte Mesafe

![5000 µs Filtreli Zemin Taraması ve Dururken Sahte Mesafe Sayımı](plots/fig4_tr_zemin_ve_sahte_mesafe.png)

Her iki sensör de aktifken ve yalnızca basit **5000 µs** debounce açıkken yapılan zemin testinde (PWM ±70 ile ±160 arası) üç kritik sorun doğrulandı:

- **Dururken sahte mesafe (Stall-Buzz):** PWM +70'de robot zeminde tamamen dururken, Sağ disk tam yarık kenarında motor titreşimiyle **2,4 saniyede 8.020 ham kenar** üretti. Basit 5000 µs filtre 7.667 kenarı reddetse de **353 sahte yarık (~3,5 m)** geçti ve tam gazın **3,25 katı** hız (**10.733 yarık/dk**) raporlandı.
- **Sağ düzgün, Sol tutarsız:** Ortalanmış Sağ sensör tüm aralıkta pürüzsüz yükseldi (geri yönde **%11–%22 daha hızlı**). Kayık Sol sensör ise PWM 135 → 150 artışında hızı **-377 yarık/dk düşecek** kadar düzensiz davrandı.
- **45 saniyede işaret değiştiren hata:** Aynı PWM +120 komutunda Sol teker ilk denemede Sağ'dan **-%31,2 daha yavaş** (1.574 vs 2.286), 45 saniye sonraki tekrarlarda ise **+%6,5 daha hızlı** (2.475 vs 2.325) ölçüldü.

---

## 5. Sertleştirilmiş 5000 µs Yazılım Testi (Son Doğrulama)

![Sertleştirilmiş 5000 µs Yazılım A/B Testi ve Geri Yön Optik Körlük](plots/fig5_tr_v3_yazilim_testi.png)

Önerilen tüm yazılım korumaları — **5000 µs yeniden tetiklemeli sessizlik filtresi**, **5.000 yarık/dk (12 ms) fiziksel hız tavanı** ve **PWM 85 altı sayım kilidi** — robota yüklenip (`ENC_CAL_V3`) zeminde 24 denemelik A/B testiyle (basit 5000 µs `GUARD OFF` vs. tam koruma `GUARD ON`) doğrulandı:

- **Yazılımın başardıkları (`GUARD ON`):** Durma testinde (PWM ±70) `GUARD OFF` Sol'da 2 ve 1 sahte yarık sızdırırken `GUARD ON` tam **0 / 0** kilit sağladı. Hareketli 12 denemede Sol'da **751/1.398 (%53,7)** ve Sağ'da **602/1.483 (%40,6)** sahte kenar elendi; ileri yöndeki **+%28'lik** şişirme temizlendi (3.030 → 2.368 ort. yarık/dk), PWM +155'te dalgalanma (CV) Sol'da **%22,7 → %15,2**, Sağ'da **%15,4 → %8,2** seviyesine düştü ve Sağ–Sol uyumu **%5,4–%10,4** bandına daraldı.
- **Yazılımın çözemediği fiziksel sınır (Geri Yön Körlüğü):** İleri yönde ortalama **%35,2** HIGH veren Sol sensör, geri yönde (-120, -135, -155) TT dişli şaftındaki eksenel boşluk diski eksenden ittiği için **%94,2–%98,9** sabit HIGH'a kilitlendi. Yüksek hızlı geri denemelerin 6'sının 5'inde hem `GUARD OFF` hem `GUARD ON` iken yarıkların **%90'ından fazlası kayboldu** (7–11 yarık, **0,7–1,9 sn** kör boşluklar); aynı anda Sağ sensör **%48,3** HIGH ile normal saydı.
- **Pil düşüşü sürdü:** `GUARD ON` ile art arda yapılan üç PWM +120 ileri sürüşte hız 44 sn'de **-%17** düştü (1.988 → 1.649 yarık/dk) ve Sol–Sağ farkı yine işaret değiştirdi (+%10,4 → -%10,7).

---

## 6. Ne Yapmalıyız? (Önerilen Çözümler)

1. **Düz gidiş ve dönüşler için MPU-6050 PID kullanın:** Sabit PWM tabloları yerine, [motors.cpp](../../firmware/maze_bot/motors.cpp) içindeki düz sürüş fonksiyonunu MPU-6050 jiroskop/açı geri beslemeli tam PID kontrolüne geçirin ve ultrasonik duvar ortalama ile destekleyin. Bu yöntem pil düşüşünü, zemin farkını ve yön asimetrisini otomatik telafi eder.
2. **Güç hattını iyileştirin:** 8× AA alkalin pil ve yüksek kayıplı L298N yerine 2S Li-Ion/LiPo pil ile MOSFET sürücü (TB6612FNG) kullanımı, -%30 ile -%49'luk gerilim çökmesini büyük ölçüde ortadan kaldırır.
3. **Enkoderler yardımcı mesafe sensörü olarak tutulacaksa:**
   - **Yazılım (doğrulandı):** Test edilen sertleştirilmiş 5000 µs korumasını (`ENC_DEBOUNCE_US = 5000UL` sessizlik filtresi + 12 ms hız tavanı + PWM 85 altı kilit + kopma izleyici) mutlaka kullanın; fakat geri yönde mekanik körlük yaşandığından enkoderi **tek başına ana kontrol kaynağı yapmayın**.
   - **Donanım:** Sol optik diski mekanik boşluğunu alarak ortalayın (HIGH %45–%55), `D2`/`D3` pinlerine 100 nF filtre kondansatörü ekleyin veya şafta bağlı **çift kanallı (A/B) manyetik Hall-effect enkoder** kullanın.

| Kontrol Yaklaşımı | Pil Değişimine Dayanım | Zemin/Yön Farkı | Sensör Riski | Öneri |
|---|---|---|---|---|
| **Sabit PWM / Hız Modeli** | Zayıf (+%58 kayma) | Zayıf (-%36 yük, %22 yön) | Yok (açık döngü) | Kullanılmamalı |
| **Optik Enkoder (Sertleştirilmiş 5000 µs)** | Orta (-%17 / 44 sn) | Zayıf (geri yönde >%90 körlük) | Orta–Yüksek (mekanik) | Yalnızca yardımcı |
| **MPU-6050 PID + Duvar Sensörü** | **Yüksek** (otomatik düzeltir) | **Yüksek** (otomatik düzeltir) | **Düşük** (titreşime dayanıklı) | **Önerilen çözüm** |
