const navToggle = document.querySelector('.nav-toggle');
const navList = document.getElementById('primary-menu');

if (navToggle && navList) {
  const setExpanded = (expanded) => {
    navToggle.setAttribute('aria-expanded', String(expanded));
    navList.classList.toggle('is-open', expanded);
  };

  navToggle.addEventListener('click', () => {
    setExpanded(navToggle.getAttribute('aria-expanded') !== 'true');
  });

  navList.addEventListener('click', (event) => {
    if (event.target.closest('a')) setExpanded(false);
  });

  document.addEventListener('keydown', (event) => {
    if (event.key === 'Escape' && navToggle.getAttribute('aria-expanded') === 'true') {
      setExpanded(false);
      navToggle.focus();
    }
  });

  const desktop = window.matchMedia('(min-width: 761px)');
  desktop.addEventListener('change', (event) => {
    if (event.matches) setExpanded(false);
  });
}

if ('IntersectionObserver' in window) {
  const links = [...document.querySelectorAll('.sidebar a[href^="#"]')];
  const targets = links
    .map((link) => document.querySelector(link.getAttribute('href')))
    .filter(Boolean);

  if (targets.length) {
    const setCurrent = (id) => {
      links.forEach((link) => {
        if (link.getAttribute('href') === `#${id}`) {
          link.setAttribute('aria-current', 'location');
        } else {
          link.removeAttribute('aria-current');
        }
      });
    };

    setCurrent(targets[0].id);

    const observer = new IntersectionObserver((entries) => {
      const visible = entries
        .filter((entry) => entry.isIntersecting)
        .sort((a, b) => a.boundingClientRect.top - b.boundingClientRect.top);
      if (visible.length) setCurrent(visible[0].target.id);
    }, { rootMargin: '-20% 0px -65% 0px', threshold: 0 });

    targets.forEach((target) => observer.observe(target));
  }
}
