// Lab9Main.c
// Runs on MSPM0G3507
// Lab 9 ECE319K
// Aryaman Modi
#include <stdio.h>
#include <stdint.h>
#include <ti/devices/msp/msp.h>
#include "../inc/ST7735.h"
#include "../inc/Clock.h"
#include "../inc/LaunchPad.h"
#include "../inc/TExaS.h"
#include "../inc/Timer.h"
#include "../inc/ADC1.h"
#include "../inc/DAC5.h"
#include "SmallFont.h"
#include "LED.h"
#include "Switch.h"
#include "Sound.h"
#include "images/images.h"
// ****note to ECE319K students****
// the data sheet says the ADC does not work when clock is 80 MHz
// however, the ADC seems to work on my boards at 80 MHz
// I suggest you try 80MHz, but if it doesn't work, switch to 40MHz
void PLL_Init(void)
{ // set phase lock loop (PLL)
  // Clock_Init40MHz(); // run this line for 40MHz
  Clock_Init80MHz(0); // run this line for 80MHz
}
uint32_t Lang = 1;
uint32_t Language;
uint32_t M = 1;
uint32_t Random32(void)
{
  M = 1664525 * M + 1013904223;
  return M;
  uint32_t Random(uint32_t n)
  {
    return (Random32() >> 16) % n;
  }
}
uint32_t prevPos = 0;
uint32_t PlayerPos = 60;
uint32_t NeedToDraw = 0;
uint32_t Score = 0; // Initialize score
uint32_t Pause = 0;
const uint16_t EnemyBlank[12 * 8] = {
    // All zero values, representing an empty (black) space
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000,
    0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000, 0x0000};
struct sprite
{
  uint32_t x;
  uint32_t y;
  const uint16_t *image;
  uint16_t h, w;
  uint32_t life;
};
typedef struct sprite sprite_t;
sprite_t Enemies1[5];
sprite_t Bullets[100];
uint32_t updateTrigger = 0;
uint32_t switchstate;
uint32_t lastswitchstate = 0;
void RemoveGroup(sprite_t Group[], uint32_t index)
{
  uint32_t count = 0;
  sprite_t Buffer;
  while (Group[count].life != 2)
  {
    count += 1;
  }
  uint32_t jumpnum = count - index;
  for (int i = 0; i <= jumpnum; i++)
  {
    Buffer.x = Group[index].x;
    Buffer.y = Group[index].y;
    Buffer.image = Group[index].image;
    Buffer.w = Group[index].w;
    Buffer.h = Group[index].h;
    Buffer.life = Group[index].life;
    Group[index].x = Group[index + 1].x;
    Group[index].y = Group[index + 1].y;
    Group[index].image = Group[index + 1].image;
    Group[index].w = Group[index + 1].w;
    Group[index].h = Group[index + 1].h;
    Group[index].life = Group[index + 1].life;
    Group[index + 1].x = Buffer.x;
    Group[index + 1].y = Buffer.y;
    Group[index + 1].image = Buffer.image;
    Group[index + 1].w = Buffer.w;
    Group[index + 1].h = Buffer.h;
    Group[index + 1].life = Buffer.life;
    index += 1;
  }
  Group[index].life = 2;
}
void AddGroup(sprite_t Group[], sprite_t element)
{
  uint32_t count = 0;
  while (Group[count].life != 2)
  {
    count += 1;
  }
  Group[count] = element;
}
uint32_t ExplosionTime = 0;
uint32_t ExplosionOccurred = 0;
sprite_t Explosion;
uint32_t ClearExplosion = 0;
void DrawPlayer(uint32_t pos)
{
  ST7735_DrawBitmap((prevPos * 120) / 4095, 159, EnemyBlank, 12, 8);
  ST7735_DrawBitmap(pos, 159, PlayerShip0, 12, 8);
}
void DrawEnemy(sprite_t Enemy)
{
  ST7735_DrawBitmap(Enemy.x, Enemy.y - 1, EnemyBlank, Enemy.w, Enemy.h);
  if (Enemy.life)
  {
    ST7735_DrawBitmap(Enemy.x, Enemy.y, Enemy.image, Enemy.w, Enemy.h);
  }
}
// Display the score on the screen
void DrawScore(void)
{
  ST7735_SetCursor(0, 0); // Set cursor to top-left
  if (Lang == 1)
    ST7735_OutString("Score: ");
  else
    ST7735_OutString("Puntaje: ");
  ST7735_OutUDec(Score); // Display the score
}
// games engine runs at 30Hz
void TIMG12_IRQHandler(void)
{
  uint32_t pos, msg;
  if ((TIMG12->CPU_INT.IIDX) == 1)
  {
    GPIOB->DOUTTGL31_0 = GREEN; // toggle PB27 (minimally intrusive debugging)
    GPIOB->DOUTTGL31_0 = GREEN; // toggle PB27 (minimally intrusive debugging)
    if (Pause)
    {
      switchstate = Switch_In(); // read switch
      if (((switchstate & 0x02) == 2) && ((lastswitchstate & 0x02) == 0))
      {
        Pause = 0;
      }
      lastswitchstate = switchstate;
    }
    else
    {
      prevPos = PlayerPos;
      PlayerPos = ADCin();
      switchstate = Switch_In();
      if (((switchstate & 0x02) == 2) && ((lastswitchstate & 0x02) == 0))
      {
        Pause = 1;
      }
      if (((switchstate & 0x01) == 1) && ((lastswitchstate & 0x01) == 0))
      {
        sprite_t bullet;
        bullet.x = (PlayerPos * 120) / 4095;
        bullet.y = 157;
        bullet.image = Bunker0;
        bullet.w = 2;
        bullet.h = 8;
        bullet.life = 1;
        AddGroup(Bullets, bullet);
        Sound_Shoot();
      }
      lastswitchstate = switchstate;
      uint32_t count = 0;
      while (Bullets[count].life != 2)
      {
        count += 1;
      }
      for (int i = 0; i < count; i++)
      {
        Bullets[i].y = Bullets[i].y - 1;
        if (Bullets[i].y < 1)
        {
          RemoveGroup(Bullets, i);
        }
      }
      for (int i = 0; i < 5; i++)
      {
        if (updateTrigger && Enemies1[i].life)
        {
          Enemies1[i].y = Enemies1[i].y + 1;
          if (Enemies1[i].y > 180)
          {
            Enemies1[i].life = 0;
          }
        }
      }
      updateTrigger = (updateTrigger + 1) & 0x01;
      if (ExplosionOccurred == 1)
      {
        ExplosionTime += 1;
      }
      if (ExplosionTime >= 25)
      {
        ExplosionTime = 0;
        ExplosionOccurred = 0;
        ClearExplosion = 1;
      }
      for (int i = 0; i < 5; i++)
      {
        for (int j = 0; j < count; j++)
        {
          if ((Enemies1[i].y >= Bullets[j].y) && (((Bullets[j].x - Enemies1[i].x - 2) >= 0) && ((Bullets[j].x - Enemies1[i].x) <= 12)) &&
              (Enemies1[i].life == 1))
          {
            ExplosionOccurred = 1;
            Sound_Explosion();
            if (Enemies1[i].image == SmallEnemy10pointA)
              Score += 1;
            else
              Score += 2;
            Explosion = Bullets[j];
            Explosion.image = SmallEnemy30pointB;
            Explosion.w = 12;
            Enemies1[i].life = 0;
            RemoveGroup(Bullets, j);
            j = j - 1;
          }
        }
      }
    }
    NeedToDraw = 1;
    GPIOB->DOUTTGL31_0 = GREEN;
  }
}
uint8_t TExaS_LaunchPadLogicPB27PB26(void)
{
  return (0x80 | ((GPIOB->DOUT31_0 >> 26) & 0x03));
}
typedef enum
{
  English,
  Spanish,
  Portuguese,
  French
} Language_t;
Language_t myLanguage = English;
typedef enum
{
  HELLO,
  GOODBYE,
  LANGUAGE
} phrase_t;
const char Hello_English[] = "Hello";
const char Hello_Spanish[] = "\xADHola!";
const char Hello_Portuguese[] = "Ol\xA0";
const char Hello_French[] = "All\x83";
const char Goodbye_English[] = "Goodbye";
const char Goodbye_Spanish[] = "Adi\xA2s";
const char Goodbye_Portuguese[] = "Tchau";
const char Goodbye_French[] = "Au revoir";
const char Language_English[] = "English";
const char Language_Spanish[] = "Espa\xA4ol";
const char Language_Portuguese[] = "Portugu\x88s";
const char Language_French[] = "Fran\x87"
                               "ais";
const char *Phrases[3][4] = {
    {Hello_English, Hello_Spanish, Hello_Portuguese, Hello_French},
    {Goodbye_English, Goodbye_Spanish, Goodbye_Portuguese, Goodbye_French},
    {Language_English, Language_Spanish, Language_Portuguese, Language_French}};
// use main1 to observe special characters
int main1(void)
{ // main1
  char l;
  __disable_irq();
  PLL_Init(); // set bus speed
  LaunchPad_Init();
  ST7735_InitPrintf();
  ST7735_FillScreen(0x0000); // set screen to black
  for (phrase_t myPhrase = HELLO; myPhrase <= GOODBYE; myPhrase++)
  {
    for (Language_t myL = English; myL <= French; myL++)
    {
      ST7735_OutString((char *)Phrases[LANGUAGE][myL]);
      ST7735_OutChar(' ');
      ST7735_OutString((char *)Phrases[myPhrase][myL]);
      ST7735_OutChar(13);
    }
  }
  Clock_Delay1ms(3000);
  ST7735_FillScreen(0x0000);
  l = 128;
  while (1)
  {
    Clock_Delay1ms(2000);
    for (int j = 0; j < 3; j++)
    {
      for (int i = 0; i < 16; i++)
      {
        ST7735_SetCursor(7 * j + 0, i);
        ST7735_OutUDec(l);
        ST7735_OutChar(' ');
        ST7735_OutChar(' ');
        ST7735_SetCursor(7 * j + 4, i);
        ST7735_OutChar(l);
        l++;
        // set screen to black
      }
    }
  }
}
// use main2 to observe graphics
int main2(void)
{ // main2
  __disable_irq();
  PLL_Init(); // set bus speed
  LaunchPad_Init();
  ST7735_InitPrintf();
  // note: if you colors are weird, see different options for
  //  ST7735_InitR(INITR_REDTAB); inside ST7735_InitPrintf()
  ST7735_FillScreen(ST7735_BLACK);
  ST7735_DrawBitmap(22, 159, PlayerShip0, 18, 8); // player ship bottom
  ST7735_DrawBitmap(53, 151, Bunker0, 18, 5);
  ST7735_DrawBitmap(42, 159, PlayerShip1, 18, 8); // player ship bottom
  ST7735_DrawBitmap(62, 159, PlayerShip2, 18, 8); // player ship bottom
  ST7735_DrawBitmap(82, 159, PlayerShip3, 18, 8); // player ship bottom
  ST7735_DrawBitmap(0, 9, SmallEnemy10pointA, 16, 10);
  ST7735_DrawBitmap(20, 9, SmallEnemy10pointB, 16, 10);
  ST7735_DrawBitmap(40, 9, SmallEnemy20pointA, 16, 10);
  ST7735_DrawBitmap(60, 9, SmallEnemy20pointB, 16, 10);
  ST7735_DrawBitmap(80, 9, SmallEnemy30pointA, 16, 10);
  for (uint32_t t = 500; t > 0; t = t - 5)
  {
    SmallFont_OutVertical(t, 104, 6); // top left
    Clock_Delay1ms(50);               // delay 50 msec
  }
  ST7735_FillScreen(0x0000);
  ST7735_SetCursor(1, 1);
  ST7735_OutString("GAME OVER");
  ST7735_SetCursor(1, 2);
  ST7735_OutString("Nice try,");
  ST7735_SetCursor(1, 3);
  ST7735_OutString("Earthling!");
  ST7735_SetCursor(2, 4);
  ST7735_OutUDec(1234);
  while (1)
  {
  }
  // set screen to black
}
// use main3 to test switches and LEDs
int main3(void)
{ // main3
  __disable_irq();
  PLL_Init(); // set bus speed
  LaunchPad_Init();
  Switch_Init(); // initialize switches
  LED_Init();    // initialize LED
  while (1)
  {
    // write code to test switches and LEDs
  }
}
// use main4 to test sound outputs
int main4(void)
{
  uint32_t last = 0, now;
  __disable_irq();
  PLL_Init(); // set bus speed
  LaunchPad_Init();
  Switch_Init();          // initialize switches
  LED_Init();             // initialize LED
  Sound_Init();           // initialize sound
  TExaS_Init(ADC0, 6, 0); // ADC1 channel 6 is PB20, TExaS scope
  __enable_irq();
  while (1)
  {
    now = Switch_In(); // one of your buttons
    if ((last == 0) && (now == 1))
    {
      Sound_Shoot(); // call one of your sounds
    }
    if ((last == 0) && (now == 2))
    {
      Sound_Killed(); // call one of your sounds
    }
    if ((last == 0) && (now == 4))
    {
      Sound_Explosion(); // call one of your sounds
    }
    if ((last == 0) && (now == 8))
    {
      Sound_Fastinvader1(); // call one of your sounds
    }
    // modify this to test all your sounds
  }
}
// Initialize enemies for a level
void InitializeEnemies(uint32_t level)
{
  uint16_t alternate = 0;
  for (int i = 0; i < level; i++)
  {
    Enemies1[i].x = 32 * i + 10;
    Enemies1[i].y = 8;
    if (alternate == 0)
    {
      Enemies1[i].image = SmallEnemy10pointA;
      alternate = 1;
    }
    else
    {
      Enemies1[i].image = SmallEnemy10pointB;
      alternate = 0;
    }
    Enemies1[i].w = 12;
    Enemies1[i].h = 8;
    Enemies1[i].life = 1;
  }
}
// Main game loop for levels
int main(void)
{
  __disable_irq();
  PLL_Init(); // set bus speed
  LaunchPad_Init();
  ST7735_InitPrintf();
  ST7735_FillScreen(ST7735_BLACK);
  ADCinit();
  Switch_Init();                                   // initialize switches
  LED_Init();                                      // initialize LED
  TExaS_Init(0, 0, &TExaS_LaunchPadLogicPB27PB26); // PB27 and PB26
  TimerG12_IntArm(80000000 / 30, 2);
  __enable_irq();
  // Initialize game
  for (int i = 0; i < 50; i++)
  {
    Bullets[i].x = 0;
    Bullets[i].y = 0;
    Bullets[i].image = Bunker0;
    Bullets[i].w = 0;
    Bullets[i].h = 0;
    Bullets[i].life = 2;
  }
  ST7735_InitPrintf();
  ST7735_FillScreen(0x0000);
  ST7735_OutString("Press 1 for English and 2 for Spanish");
  ST7735_SetCursor(1, 2);
  ST7735_OutString("2 for Spanish");
  ST7735_OutChar(13);
  while (1)
  {
    switchstate = Switch_In();
    if ((switchstate & 0x01) == 1)
    {
      Language = English;
      break;
    }
    if ((switchstate & 0x02) == 2)
    {
      Lang = 2;
      Language = Spanish;
      break;
    }
  }
  ST7735_InitPrintf();
  ST7735_FillScreen(0x0000);
  phrase_t myPhrase = HELLO;
  Language_t myL = Language;
  ST7735_OutString((char *)Phrases[myPhrase][myL]);
  ST7735_OutChar(13);
  Clock_Delay1ms(1000);
  // Start game
  for (uint32_t level = 1; level <= 3; level++)
  {
    ST7735_FillScreen(ST7735_BLACK);
    /
        if (Language == English)
            ST7735_OutString(" Level: ");
    else ST7735_OutString(" Nivel: ");
    ST7735_OutUDec(level);
    Clock_Delay1ms(1000);
    InitializeEnemies(level);
    while (1)
    {
      uint32_t EnemiesNotThere = 0;
      if (NeedToDraw == 1)
      {
        NeedToDraw = 0;
        DrawPlayer((PlayerPos * 120) / 4095);
        DrawScore(); // Display score
        // Draw enemies
        for (int i = 0; i < level; i++)
        {
          if (Enemies1[i].life != 1)
          {
            EnemiesNotThere += 1;
          }
          DrawEnemy(Enemies1[i]);
        }
        uint32_t count = 0;
        while (Bullets[count].life != 2)
        {
          count += 1;
        }
        for (int i = 0; i < count; i++)
        {
          ST7735_DrawBitmap(Bullets[i].x, Bullets[i].y + 1, EnemyBlank,
                            Bullets[i].w, Bullets[i].h);
          ST7735_DrawBitmap(Bullets[i].x, Bullets[i].y, Bullets[i].image,
                            Bullets[i].w, Bullets[i].h);
        }
        if (ExplosionOccurred)
        {
          ST7735_DrawBitmap(Explosion.x, Explosion.y, Explosion.image,
                            Explosion.w, Explosion.h);
        }
        // Check if all enemies have been killed
        if (EnemiesNotThere == level)
        {
          break; // Proceed to next level
        }
      }
    }
  }
  // Game Over screen
  Sound_Killed();
  ST7735_FillScreen(0x0000);
  if (Language == English)
  {
    if (Score == 8)
    {
      ST7735_SetCursor(6, 1);
      ST7735_OutString("YOU WIN!");
      ST7735_SetCursor(2, 2);
      ST7735_OutString("You beat them all!");
    }
    else
    {
      ST7735_SetCursor(6, 1);
      ST7735_OutString("GAME OVER");
      ST7735_SetCursor(3, 2);
      ST7735_OutString("Nice try,");
      ST7735_SetCursor(3, 3);
      ST7735_OutString("Earthling!");
    }
    ST7735_SetCursor(5, 4);
    ST7735_OutString("Score: ");
    ST7735_OutUDec(Score); // Display the final score
    ST7735_OutString("/8");
  }
  else
  {
    if (Score == 8)
    {
      ST7735_SetCursor(6, 1);
      ST7735_OutString("¡TU GANAS!");
      ST7735_SetCursor(2, 2);
      ST7735_OutString("Los venciste a todos!");
    }
    else
    {
      ST7735_SetCursor(6, 1);
      ST7735_OutString("JUEGO TERMINADO");
      ST7735_SetCursor(3, 2);
      ST7735_OutString("Buen intento,");
      ST7735_SetCursor(3, 3);
      ST7735_OutString("humano");
    }
  }
  ST7735_SetCursor(5, 4);
  ST7735_OutString("Puntaje: ");
  ST7735_OutUDec(Score); // Display the final score
  ST7735_OutString("/8");
  while (1)
  {
  }
}