// apt install libglfw3-dev
// gcc 00_display.c -o display -O3 -lglfw -lGL -lm

#include <GLFW/glfw3.h>
#include <stdint.h>
#include <stdlib.h>
#include <math.h>
#include <stdio.h>
#include <string.h>
#include <time.h>
#include <stdbool.h>
#include <limits.h>
#include <errno.h>

#include <fcntl.h>
#include <unistd.h>
#include <sys/types.h>
#include <sys/mman.h>
#include <sys/stat.h>
#include <unistd.h>
#include <sys/wait.h>
#include <math.h>
#include <semaphore.h>

#define WIDTH  640
#define HEIGHT 480
#define COMP 3


typedef struct __attribute__((packed)) {
    uint16_t bfType;
    uint32_t bfSize;
    uint16_t bfReserved1;
    uint16_t bfReserved2;
    uint32_t bfOffBits;
} t_bmp_fileheader;

typedef struct __attribute__((packed)) {
    uint32_t biSize;
    int32_t  biWidth;
    int32_t  biHeight;
    uint16_t biPlanes;
    uint16_t biBitCount;
    uint32_t biCompression;
    uint32_t biSizeImage;
    int32_t  biXPelsPerMeter;
    int32_t  biYPelsPerMeter;
    uint32_t biClrUsed;
    uint32_t biClrImportant;
} t_bmp_infoheader;

typedef struct {
    void *ptr;
    size_t size;
    t_bmp_fileheader *fileheader;
    t_bmp_infoheader *infoheader;
    void * data;
} t_image;

typedef struct {
    sem_t original_ready_gray;
    sem_t original_ready_farben;
    sem_t grayscale_ready;
    sem_t farben_ready;
    sem_t blur_ready;
    sem_t subtract_ready;
    sem_t starsColored_ready;
} t_pipeline_sync;







// Functions
//-----------------------------------------------------




void invalidateImage(t_image *image) {
    if (image == NULL)
        return;

    free(image->ptr);

    image->ptr = NULL;
    image->size = 0;
    image->fileheader = NULL;
    image->infoheader = NULL;
    image->data = NULL;
}

//copies a file into the memory
//@param filename the filename to be read
//@return object containig pointer and size of the memory segment
t_image readFileToMemory(const char * filename){
  FILE *fp = fopen(filename, "rb"); 
  
  if(fseek(fp,0L, SEEK_END) != 0){
    //fprintf(stderr, "fseek failed\n");
    printf("fseek failed\n");
    fclose(fp);
    exit(1);
  }
  t_image mm;
  
  mm.size = ftell(fp);
  rewind(fp);
  mm.ptr = malloc(mm.size);
  fread(mm.ptr, mm.size, 1, fp);
  mm.fileheader = (t_bmp_fileheader *) mm.ptr;
  mm.infoheader = (t_bmp_infoheader *) (mm.ptr + 14);
  mm.data = mm.ptr + mm.fileheader->bfOffBits;
  
  fclose(fp);
  return mm;
}

void printImageInfo(t_image *image){
  printf("BITMAPFILEHEADER\n");
  printf("Offset: 0x00 Byte: 2 bfType : %x\n", image->fileheader->bfType);
  printf("Offset: 0x02 Byte: 4 bfSize : 0x%x\n",  image->fileheader->bfSize);
  printf("Offset: 0x06 Byte: 2 bfReserved1 : 0x%x\n", image->fileheader->bfReserved1);
  printf("Offset: 0x08 Byte: 2 bfReserved2 : 0x%x\n", image->fileheader->bfReserved2);
  printf("Offset: 0x0A Byte: 4 bfOffBits : 0x%x\n", image->fileheader->bfOffBits);

  printf("BITMAPINFOHEADER\n");  
  printf("Offset: 0x0E Byte: 4 biSize : 0x%x\n", image->infoheader->biSize);
  printf("Offset: 0x12 Byte: 4 biWidth : 0x%x (%u)\n", image->infoheader->biWidth, image->infoheader->biWidth);
  printf("Offset: 0x16 Byte: 4 biHeight : 0x%x (%d)\n", image->infoheader->biHeight, image->infoheader->biHeight);
  printf("Offset: 0x1A Byte: 2 biPlanes : 0x%x\n", image->infoheader->biPlanes);
  printf("Offset: 0x1C Byte: 2 biBitCount : 0x%x\n", image->infoheader->biBitCount);
  printf("Offset: 0x1E Byte: 4 biCompression : 0x%x\n", image->infoheader->biCompression);
  printf("Offset: 0x22 Byte: 4 biSizeImage : 0x%x\n", image->infoheader->biSizeImage);
  printf("Offset: 0x26 Byte: 4 biXPelsPerMeter : 0x%x\n", image->infoheader->biXPelsPerMeter);
  printf("Offset: 0x2A Byte: 4 biYPelsPerMeter : 0x%x\n", image->infoheader->biYPelsPerMeter);
  printf("Offset: 0x2E Byte: 4 biClrUsed : 0x%x\n", image->infoheader->biClrUsed);
  printf("Offset: 0x32 Byte: 4 biClrImportant : 0x%x\n",image->infoheader->biClrImportant); 
}


// Original File into Shared Memory
void original_shm_einlesen(size_t height, size_t width, const t_image *image, t_pipeline_sync * sync){
  int fd_imageOriginal = shm_open("/shm_fd_imageOriginal", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageOriginal, width * height * COMP);
  unsigned char (*imageOriginal)[width][COMP] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageOriginal, 0);

  const uint8_t *src = (const uint8_t *)image->data;
  size_t reihe_imageOriginal = (width * COMP) + ((4 - ((width * COMP) % 4)) % 4);

  for (size_t y = 0; y < height; y++) {
    const uint8_t *src_row = src + y * reihe_imageOriginal;
    for (size_t x = 0; x < width; x++) {
        imageOriginal[y][x][0] = src_row[x * COMP + 0]; // B
        imageOriginal[y][x][1] = src_row[x * COMP + 1]; // G
        imageOriginal[y][x][2] = src_row[x * COMP + 2]; // R
    }
  }
  sem_post(&sync->original_ready_gray);
  sem_post(&sync->original_ready_farben);
}


// Grayscale: originales Bild
void grayscale_filter_and_shm(size_t height, size_t width, t_pipeline_sync * sync){
  sem_wait(&sync->original_ready_gray);
  int fd_imageOriginal = shm_open("/shm_fd_imageOriginal", O_RDWR, 0666);
  unsigned char (*imageOriginal)[width][COMP] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageOriginal, 0);
  
  int fd_imageGrayscale = shm_open("/shm_fd_imageGrayscale", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageGrayscale, width * height);
  unsigned char (*imageGrayscale)[width] = mmap(NULL, width * height, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageGrayscale, 0);
  
  double wert = 0;

  for (size_t y = 0; y < height; y++) {
    for (size_t x = 0; x < width; x++) {
      // https://www.quora.com/How-do-you-turn-an-image-into-grayscale-in-C
      wert = imageOriginal[y][x][0] * 0.114 + imageOriginal[y][x][1] * 0.587 + imageOriginal[y][x][2] * 0.299;
      imageGrayscale[y][x] = (unsigned char)wert;
    }
  }
  sem_post(&sync->grayscale_ready);
}


// https://www.geeksforgeeks.org/dsa/program-change-rgb-color-model-hsv-color-model/
double rgb_to_hsv(unsigned char b_char, unsigned char g_char, unsigned char r_char)
{

    // R, G, B values are divided by 255
    // to change the range from 0..255 to 0..1
    double r = r_char / 255.0;
    double g = g_char / 255.0;
    double b = b_char / 255.0;

    // h, s, v = hue, saturation, value
    double cmax = fmax(r, fmax(g, b)); // maximum of r, g, b
    double cmin = fmin(r, fmin(g, b)); // minimum of r, g, b
    double diff = cmax - cmin; // diff of cmax and cmin.
    double h = -1, s = -1;

    // if cmax and cmax are equal then h = 0
    if (cmax == cmin)
        h = 0;

    // if cmax equal r then compute h
    else if (cmax == r)
        h = fmod(60 * ((g - b) / diff) + 360, 360);

    // if cmax equal g then compute h
    else if (cmax == g)
        h = fmod(60 * ((b - r) / diff) + 120, 360);

    // if cmax equal b then compute h
    else if (cmax == b)
        h = fmod(60 * ((r - g) / diff) + 240, 360);

    // if cmax equal zero
    if (cmax == 0)
        s = 0;
    else
        s = (diff / cmax) * 100;

    // compute v
    double v = cmax * 100;

    if (s <= 25.0 || v <= 25.0) // Schwarz, grau, weiß entfernt
        h = -1.0;
    
    return h;
}


// Farben-Grayscale: Blau, Rot, Gelb
void brg_shm_einlesen(size_t height, size_t width, t_pipeline_sync * sync){
  sem_wait(&sync->original_ready_farben);
  int fd_imageOriginal = shm_open("/shm_fd_imageOriginal", O_RDWR, 0666);
  unsigned char (*imageOriginal)[width][COMP] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageOriginal, 0);
  
  int fd_imageBRG = shm_open("/shm_fd_imageBRG", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageBRG, width * height * COMP);
  unsigned char (*imageBRG)[width] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBRG, 0);
  
  double h = 0;

  for (size_t y = 0; y < height; y++) {
    for (size_t x = 0; x < width; x++) {
      h = rgb_to_hsv(imageOriginal[y][x][0], imageOriginal[y][x][1], imageOriginal[y][x][2]);
      if (h >= 0){
        if (h >= 200.0 && h <= 260.0) // Bereich Blau
          imageBRG[y+0*height][x] = 255;
        else
          imageBRG[y+0*height][x] = 0;

        if (h >= 340.0 || h <= 20.0) // Bereich Rot
          imageBRG[y+1*height][x] = 255;
        else
          imageBRG[y+1*height][x] = 0;

        if (h >= 40.0 && h <= 70.0) // Bereich Gelb
          imageBRG[y+2*height][x] = 255;
        else
          imageBRG[y+2*height][x] = 0;
      }
      else{
        imageBRG[y+0*height][x] = 0;
        imageBRG[y+1*height][x] = 0;
        imageBRG[y+2*height][x] = 0;
      }
    }
  }
  sem_post(&sync->farben_ready);
}



void blur_filter_and_shm(size_t height, size_t width, t_pipeline_sync * sync)
{
  sem_wait(&sync->grayscale_ready);
  int gaussianBlur_filter[3][3] = {
    {1, 2, 1},
    {2, 4, 2},
    {1, 2, 1}
  };

  int sum = 0;

  int fd_imageGrayscale = shm_open("/shm_fd_imageGrayscale", O_RDWR, 0666);
  unsigned char (*imageGrayscale)[width] = mmap(NULL, width * height, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageGrayscale, 0);

  int fd_imageBlur = shm_open("/shm_fd_imageBlur", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageBlur, height * width);
  unsigned char (*imageBlur)[width] = mmap(NULL, height * width, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBlur, 0);
  
  // buffer
  int fd_buffer = shm_open("/shm_fd_buffer", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_buffer, height * width);
  unsigned char (*buffer)[width] = mmap(NULL, height * width, PROT_READ | PROT_WRITE, MAP_SHARED, fd_buffer, 0);
  
  for (int i = 0; i < 15; i++)
  {
    for (int y = 1; y < height - 1; y++)  // hautpschleife bild y
      {
      for (int x = 1; x < width - 1; x++)  // hauptschleife bild x
        {
          
        for (int y_f = -1; y_f < 2; y_f++)  // filter schleife bild y
          {
          for (int x_f = -1; x_f < 2; x_f++)  // filter schleife bild x
            {
            //onenote erklärung verwenden
            if (i >= 1)
            {
              sum +=  imageBlur[y_f + y][x_f + x] * gaussianBlur_filter[y_f + 1][x_f + 1];
            }
            else
              sum +=  imageGrayscale[y_f + y][x_f + x] * gaussianBlur_filter[y_f + 1][x_f + 1]; // 1step: aktuelles pixel mal pixel im filter rechnen  und // 2ter step: summe von multiplizieren bereich berechnen
            }
          }
        buffer[y][x] = (unsigned char)(sum / 16);
        sum = 0;
      }
    }
    memcpy(imageBlur, buffer, height * width);
  }
  sem_post(&sync->blur_ready);
}





// Subtract: Grayscale & Blur
void subtract_grayscale_and_blur(size_t height, size_t width, t_pipeline_sync * sync){
  sem_wait(&sync->blur_ready);
  int fd_imageGrayscale = shm_open("/shm_fd_imageGrayscale", O_RDWR, 0666);
  unsigned char (*imageGrayscale)[width] = mmap(NULL, width * height, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageGrayscale, 0);

  int fd_imageBlur = shm_open("/shm_fd_imageBlur", O_RDWR, 0666);
  unsigned char (*imageBlur)[width] = mmap(NULL, height * width, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBlur, 0);
  
  int fd_imageSubtract = shm_open("/shm_fd_imageSubtract", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_imageSubtract, width * height);
  unsigned char (*imageSubtract)[width] = mmap(NULL, width * height, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageSubtract, 0);
  
  int wert = 0;
  int threshold = 25;

  for (int y = 1; y < height - 1; y++)
  {
    for (int x = 1; x < width - 1; x++)
    {
      wert = (int)imageGrayscale[y][x] - (int)imageBlur[y][x];

      if (wert > threshold)
        imageSubtract[y][x] = 255;
      else
        imageSubtract[y][x] = 0;
    }
  }
  sem_post(&sync->subtract_ready);
}


// StarsColored
void starsColored_function(size_t height, size_t width, t_pipeline_sync * sync){
  sem_wait(&sync->subtract_ready);
  sem_wait(&sync->farben_ready);
  int fd_imageSubtract = shm_open("/shm_fd_imageSubtract", O_RDWR, 0666);
  unsigned char (*imageSubtract)[width] = mmap(NULL, width * height, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageSubtract, 0);

  int fd_imageBRG = shm_open("/shm_fd_imageBRG", O_RDWR, 0666);
  unsigned char (*imageBRG)[width] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBRG, 0);
  
  int fd_starsColored = shm_open("/shm_fd_starsColored", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_starsColored, width * height * COMP);
  unsigned char (*starsColored)[width] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_starsColored, 0);

  for (int y = 1; y < height - 1; y++)
  {
    for (int x = 1; x < width - 1; x++)
    {
      if (imageSubtract[y][x] && imageBRG[y+0*height][x])
        starsColored[y+0*height][x] = 255;
      else
        starsColored[y+0*height][x] = 0;

      if (imageSubtract[y][x] && imageBRG[y+1*height][x])
        starsColored[y+1*height][x] = 255;
      else
        starsColored[y+1*height][x] = 0;

      if (imageSubtract[y][x] && imageBRG[y+2*height][x])
        starsColored[y+2*height][x] = 255;
      else
        starsColored[y+2*height][x] = 0;
    }
  }
}


// StarsCount
void starsCount_function(size_t height, size_t width, t_pipeline_sync * sync){
  sem_wait(&sync->starsColored_ready);
  int fd_starsColored = shm_open("/shm_fd_starsColored", O_RDWR, 0666);
  unsigned char (*starsColored)[width] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_starsColored, 0);
  
  int fd_starsCount = shm_open("/shm_fd_starsCount", O_CREAT | O_RDWR, 0666);
  ftruncate(fd_starsCount, width * height * COMP);
  unsigned char (*starsCount)[width] = mmap(NULL, width * height * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_starsCount, 0);

  for (int y = 0; y < height; y++)
  {
    for (int x = 0; x < width; x++)
    {
      
    }
  }


}


// adam
void worker_original(size_t height, size_t width, const t_image *image, t_pipeline_sync * sync)
{
  original_shm_einlesen(height, width, image, sync);

  exit(0);
}

void worker_grayscale(size_t height, size_t width, t_pipeline_sync * sync)
{
  grayscale_filter_and_shm(height, width, sync);

  exit(0);
}

void worker_farben(size_t height, size_t width, t_pipeline_sync * sync)
{
  brg_shm_einlesen(height, width, sync);

  exit(0);
}

void worker_blur(size_t height, size_t width, t_pipeline_sync * sync)
{
  blur_filter_and_shm(height, width, sync);

  exit(0);
}

void worker_subtract(size_t height, size_t width, t_pipeline_sync * sync)
{
  subtract_grayscale_and_blur(height, width, sync);

  exit(0);
}

void worker_starsColored(size_t height, size_t width, t_pipeline_sync * sync)
{
  starsColored_function(height, width, sync);

  exit(0);
}
//


int main(void) { // DISPATCHER!

  struct timespec start, end;
  clock_gettime(CLOCK_MONOTONIC, &start);
/*
  //https://esahubble.org/images/heic1509a/
  clock_t start = clock();*/
  t_image image = readFileToMemory("heic1509a.bmp");

  printImageInfo(&image);
  
  size_t biWidth = abs(image.infoheader->biWidth);
  size_t biHeight = abs(image.infoheader->biHeight);
  
  if(image.infoheader->biBitCount != 24 || image.infoheader->biCompression != 0){
    printf("unsupported\n");
    invalidateImage(&image);
    exit(3);
  }

  // adam
  t_pipeline_sync *sync = mmap(NULL, sizeof(t_pipeline_sync), PROT_READ | PROT_WRITE, MAP_SHARED | MAP_ANONYMOUS, -1, 0);

  sem_init(&sync->original_ready_gray, 1, 0);
  sem_init(&sync->original_ready_farben, 1, 0);
  sem_init(&sync->grayscale_ready, 1, 0);
  sem_init(&sync->farben_ready, 1, 0);
  sem_init(&sync->blur_ready, 1, 0);
  sem_init(&sync->subtract_ready, 1, 0);
  sem_init(&sync->starsColored_ready, 1, 0);
  //

  //original_shm_einlesen(biHeight, biWidth, &image);

  // adam
  pid_t original_pid = fork();

  if (original_pid == 0)
    worker_original(biHeight, biWidth, &image, sync);


  pid_t grayscale_pid = fork();

  if (grayscale_pid == 0)
    worker_grayscale(biHeight, biWidth, sync);


  pid_t farben_pid = fork();

  if (farben_pid == 0)
    worker_farben(biHeight, biWidth, sync);


  pid_t blur_pid = fork();

  if (blur_pid == 0)
    worker_blur(biHeight, biWidth, sync);


  pid_t subtract_pid = fork();

  if (subtract_pid == 0)
    worker_subtract(biHeight, biWidth, sync);


  pid_t starsColored_pid = fork();

  if (starsColored_pid == 0)
    worker_starsColored(biHeight, biWidth, sync);


  waitpid(original_pid, NULL, 0);
  waitpid(grayscale_pid, NULL, 0);
  waitpid(farben_pid, NULL, 0);
  waitpid(blur_pid, NULL, 0);
  waitpid(subtract_pid, NULL, 0);
  waitpid(starsColored_pid, NULL, 0);
  //

/*
  clock_t end = clock();
  float seconds = (float)(end - start) / CLOCKS_PER_SEC;
  printf("time: %f\n",seconds);
*/

  clock_gettime(CLOCK_MONOTONIC, &end);
  double seconds = (end.tv_sec - start.tv_sec) + (end.tv_nsec - start.tv_nsec) / 1e9;
  printf("Echte Laufzeit: %f Sekunden\n", seconds);

  //https://www.glfw.org/docs/latest/quick.html
  if (!glfwInit()) return -1;

  GLFWwindow* window = glfwCreateWindow(WIDTH, HEIGHT, "Framebuffer", NULL, NULL);
  if (!window) {
      glfwTerminate();
      return -1;
  } 

  glfwMakeContextCurrent(window);
  glfwSwapInterval(1); // vsync


  int fd_imageBRG = shm_open("/shm_fd_imageBRG", O_RDWR, 0666);
  unsigned char (*imageBRG)[biWidth] = mmap(NULL, biWidth * biHeight * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBRG, 0);

  int fd_imageSubtract = shm_open("/shm_fd_imageSubtract", O_CREAT | O_RDWR, 0666);
  unsigned char (*imageSubtract)[biWidth] = mmap(NULL, biWidth * biHeight, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageSubtract, 0);

  int fd_starsColored = shm_open("/shm_fd_starsColored", O_CREAT | O_RDWR, 0666);
  unsigned char (*starsColored)[biWidth] = mmap(NULL, biWidth * biHeight * COMP, PROT_READ | PROT_WRITE, MAP_SHARED, fd_starsColored, 0);

  int fd_imageBlur = shm_open("/shm_fd_imageBlur", O_CREAT | O_RDWR, 0666);
  unsigned char (*imageBlur)[biWidth] = mmap(NULL, biHeight * biWidth, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageBlur, 0);

  int fd_imageGrayscale = shm_open("/shm_fd_imageGrayscale", O_CREAT | O_RDWR, 0666);
  unsigned char (*imageGrayscale)[biWidth] = mmap(NULL, biWidth * biHeight, PROT_READ | PROT_WRITE, MAP_SHARED, fd_imageGrayscale, 0);

  unsigned char *gelbes_bild = &imageSubtract[0*biHeight][0];

  // Wichtig für 2D-Arrays ohne BMP-Zeilen-Padding:
  glPixelStorei(GL_UNPACK_ALIGNMENT, 1);
/*
  while (!glfwWindowShouldClose(window)) {

    int fbw, fbh;
    glfwGetFramebufferSize(window, &fbw, &fbh);
    glViewport(0, 0, fbw, fbh);

    glRasterPos2f(-1.0f, -1.0f);
    glPixelZoom((float)fbw / biWidth, (float)fbh / biHeight);

    glDrawPixels(biWidth, biHeight, GL_LUMINANCE, GL_UNSIGNED_BYTE, gelbes_bild);

    glfwSwapBuffers(window);
    glfwPollEvents();
  }*/

int modus = 0;
int letzter_modus = -1;

const char *titel[] = {
    "1: Grayscale", "2: Blur", "3: Subtract",
    "4: Stars Blau", "5: Stars Rot", "6: Stars Gelb"
};
unsigned char *bilder[] = {
    &imageGrayscale[0][0],
    &imageBlur[0][0],
    &imageSubtract[0][0],
    &starsColored[0 * biHeight][0],
    &starsColored[1 * biHeight][0],
    &starsColored[2 * biHeight][0]
};

while (!glfwWindowShouldClose(window)) {
  for (int k = 0; k < 6; k++) {
    if (glfwGetKey(window, GLFW_KEY_1 + k) == GLFW_PRESS)
      modus = k;
  }
  if (modus != letzter_modus) {
    glfwSetWindowTitle(window, titel[modus]);
    letzter_modus = modus;
  }

  int fbw, fbh;
  glfwGetFramebufferSize(window, &fbw, &fbh);
  glViewport(0, 0, fbw, fbh);

  glClear(GL_COLOR_BUFFER_BIT);

  glRasterPos2f(-1.0f, -1.0f);
  glPixelZoom((float)fbw / biWidth, (float)fbh / biHeight);

  glDrawPixels(biWidth, biHeight, GL_LUMINANCE, GL_UNSIGNED_BYTE, bilder[modus]);

  glfwSwapBuffers(window);
  glfwPollEvents();
}
  


  glfwTerminate();
  invalidateImage(&image);
  //invalidateImage(&image1);


  return 0;
}